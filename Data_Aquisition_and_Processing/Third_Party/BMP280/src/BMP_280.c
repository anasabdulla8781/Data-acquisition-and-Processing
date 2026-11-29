/*
 * BMP_280.c
 *
 *  Created on: Mar 3, 2026
 *      Author: ANAS
 */

#include <stddef.h>
#include <BMP_280.h>
#include <STM32_SPI.h>

/* Internal Function Declarations */
static void bmp280_sensor_read(SPI_Transaction *transaction_structure);
static void Sensor_write_BMP280(SPI_Transaction *transaction_structure);
static void Sensor_calibration_BMP280(SPI_Transaction *calibration_transaction, calibration_structure *calib_data);
static void temperature_pressure_processing(calibration_structure *calib_data, raw_measrement_structure *raw_data, processed_measrement_structure *actual_data);
static uint8_t temperature_compensation(calibration_structure *calib_data, raw_measrement_structure *raw_data, processed_measrement_structure *actual_data);
static uint8_t pressure_compensation(calibration_structure *calib_data, raw_measrement_structure *raw_data, processed_measrement_structure *actual_data);
static uint8_t bmp280_read_chip_id(void);

/// **************************************** Mandatory configurations for the sensor - Start ************************************************
// Common array to store the rx from sensor , Calibration values and TX Buffer
static uint8_t bmp280_rx_buffer[BMP280_RX_BUFFER_SIZE];
static uint8_t bmp280_calibration_buffer[BMP280_RX_BUFFER_SIZE];
static uint8_t bmp280_tx_buffer[BMP280_TX_BUFFER_SIZE];
static uint8_t bmp280_chip_id_buffer[1];

// Variable needed for the compensation ( Mentioned in the sensor datasheet )
static int32_t t_fine;

// Device configuration for BMP280 ( How the slave is connected ) - Fixed configuration
SPI_Device BMP280_Sensor =
{		.spi_ptr = spi1_ptr ,							// Spi module pointer of the peripheral the device is connected
		.gpio_ptr = gpioa_ptr ,							// GPIO module pointer where the device is connected
		.cs_pin = PIN4,									// Seperate CS pin for properly control it
		.port = PORTA,
};

// Transaction configuration for each kind of transaction - Temperature and Pressure measurement
SPI_Transaction temperature_pressure_transaction =
{
		.device_pointer = &BMP280_Sensor,				// Pointer to the device structure
		.transfer_method = SPI_TRANSFER_POLLING,		// How the data transfer happened
		.rx_buffer = bmp280_rx_buffer,					// Common rx buffer
		.tx_buffer = NULL,								// No need to keep any tx for writing .. We can write FF for each transactions
		.data_length = 6,								// Temperature measurement need 6bytes to read
		.register_address =BMP280_RAW_TEMP_PRESSURE,	// Register address for pressure and temperature reading
};

// Transaction configuration for each kind of transaction - For checking out transaction
SPI_Transaction status_transaction =
{
		.device_pointer = &BMP280_Sensor,
		.rx_buffer = bmp280_rx_buffer,
		.tx_buffer = NULL,
		.data_length = 1,
		.register_address = BMP280_STATUS_REG,
		.transfer_method = SPI_TRANSFER_POLLING
};

// Transaction configuration for each kind of transaction - For calibration
static SPI_Transaction calibration_transaction =
{
		.rx_buffer = bmp280_calibration_buffer,
		.tx_buffer = NULL,
		.data_length = 24,
		.register_address = BMP280_CALIBERATION_REG_START,
		.transfer_method = SPI_TRANSFER_POLLING,
		.device_pointer = &BMP280_Sensor,
};

// Transaction configuration for each kind of transaction - For waking up the sensor out of sleep
static SPI_Transaction wakeup_transaction =
{
		.rx_buffer = NULL,
		.tx_buffer = bmp280_tx_buffer,
		.data_length = 1,
		.register_address = 0xF4,
		.transfer_method = SPI_TRANSFER_POLLING,
		.device_pointer = &BMP280_Sensor
};

static SPI_Transaction chip_id_transaction =
{
		.device_pointer = &BMP280_Sensor,
		.transfer_method = SPI_TRANSFER_POLLING,
		.rx_buffer = bmp280_chip_id_buffer,
		.tx_buffer = NULL,
		.data_length = 1,
		.register_address = BMP280_CHIP_ID_REG
};

// Structure to store the measured values
// 1 - Calibration parameters
calibration_structure calib_data;

// 2- Temperature and pressure raw measurement
raw_measrement_structure raw_data;

// 3- Temperature and pressure actual measurement
processed_measrement_structure actual_data;


void bmp280_sensor_read(SPI_Transaction* transaction_structure)
{
	// first safety check
	if (transaction_structure == NULL)
	{
		return;
	}

	// Variable declarations
	SPI_Device* device_pointer = transaction_structure->device_pointer;				// The device configuration for this transaction
	uint8_t register_address = transaction_structure->register_address;				// Register to be read
	uint32_t data_length = transaction_structure->data_length;						// Number of bytes to be read
	uint8_t * rx_buffer = transaction_structure->rx_buffer;							// Buffer to store the recieved data

	/// Second Safety check
	if( device_pointer == NULL || rx_buffer == NULL || data_length == 0)
	{
	    return;
	}

	/// STEP 1 - Send the CS bit low in the starting
	gpio_output_operations(device_pointer->gpio_ptr,device_pointer->cs_pin,SET_LOW);
	/// Added a small delay after making that pin
	for(volatile int i=0;i<200;i++);

	/// STEP 2 - Send the first byte address in read mode so that the reading will start . No need to read the return value . That will be garbage
	rx_buffer[0] = spi_transfer(transaction_structure, (register_address |BMP280_SPI_READ_MASK));

	/// STEP 3 - recieve the buffers in the bursting way
	for (uint32_t i=0 ; i<data_length ; i++)
	{
		rx_buffer[i] = spi_transfer(transaction_structure , 0xFF);
	}

	/// STEP 4 - Completed the data transfer . Now make the CS pin high
	gpio_output_operations(device_pointer->gpio_ptr,device_pointer->cs_pin,SET_HIGH);
}

/// Reading compensation values
void Sensor_calibration_BMP280(SPI_Transaction* calibration_transaction , calibration_structure* calib_data)
{
	// Safety check
	if(calibration_transaction == NULL || calib_data == NULL)
	{
	    return;
	}
	uint8_t* rx_buffer = calibration_transaction->rx_buffer;
	// Read the caliberation bytes
	bmp280_sensor_read(calibration_transaction);
	/// Fill the structure based on the rx buffer and caliberation structure

		/* Temperature calibration */
	calib_data->dig_T1 = (rx_buffer[1] << 8) | rx_buffer[0];
	calib_data->dig_T2 = (rx_buffer[3] << 8) | rx_buffer[2];
	calib_data->dig_T3 = (rx_buffer[5] << 8) | rx_buffer[4];
		/* Pressure calibration */
	calib_data->dig_P1 = (rx_buffer[7] << 8) | rx_buffer[6];
	calib_data->dig_P2 = (rx_buffer[9] << 8) | rx_buffer[8];
	calib_data->dig_P3 = (rx_buffer[11] << 8) | rx_buffer[10];
	calib_data->dig_P4 = (rx_buffer[13] << 8) | rx_buffer[12];
	calib_data->dig_P5 = (rx_buffer[15] << 8) | rx_buffer[14];
	calib_data->dig_P6 = (rx_buffer[17] << 8) | rx_buffer[16];
	calib_data->dig_P7 = (rx_buffer[19] << 8) | rx_buffer[18];
	calib_data->dig_P8 = (rx_buffer[21] << 8) | rx_buffer[20];
	calib_data->dig_P9 = (rx_buffer[23] << 8) | rx_buffer[22];
}

/// Process the temperature and pressure and store in its structure
void temperature_pressure_processing(calibration_structure* calib_data, raw_measrement_structure* raw_data , processed_measrement_structure* actual_data)
{
	raw_data->raw_pressure = ( ((uint32_t)bmp280_rx_buffer[0]) <<12 | ((uint32_t)bmp280_rx_buffer[1]) <<4 | ((uint32_t)bmp280_rx_buffer[2]) >> 4 );
	raw_data->raw_temp = 	 ( ((uint32_t)bmp280_rx_buffer[3]) <<12 | ((uint32_t)bmp280_rx_buffer[4]) <<4 | ((uint32_t)bmp280_rx_buffer[5]) >> 4 );

	temperature_compensation (calib_data , raw_data , actual_data);
	pressure_compensation(calib_data , raw_data , actual_data);
}

// Copy of the compensate temperature function based on the data sheet
uint8_t temperature_compensation(calibration_structure* calib_data, raw_measrement_structure* raw_data, processed_measrement_structure* actual_data)
{
	if(calib_data == NULL || raw_data == NULL || actual_data == NULL)
	{
	    return 0;
	}

	int32_t var1, var2, final_temp;

    var1 = ((((raw_data->raw_temp >> 3) - ((int32_t)calib_data->dig_T1 << 1))) * ((int32_t)calib_data->dig_T2)) >> 11;
    var2 = (((((raw_data->raw_temp >> 4) - ((int32_t)calib_data->dig_T1)) * ((raw_data->raw_temp >> 4) - ((int32_t)calib_data->dig_T1))) >> 12) * ((int32_t)calib_data->dig_T3)) >> 14;

    t_fine = var1 + var2;

    final_temp = (t_fine * 5 + 128) >> 8;
    actual_data->actual_temp = final_temp;
    return 1;
}

/// Copy of the compensate pressure function based on the data sheet
uint8_t pressure_compensation(calibration_structure* calib_data, raw_measrement_structure* raw_data, processed_measrement_structure* actual_data)
{
    if(calib_data == NULL || raw_data == NULL)
        return 0;

    int64_t var1, var2, pressure;
    int32_t adc_P = raw_data->raw_pressure;

    var1 = ((int64_t)t_fine) - 128000;

    var2 = var1 * var1 * (int64_t)calib_data->dig_P6;
    var2 = var2 + ((var1 * (int64_t)calib_data->dig_P5) << 17);
    var2 = var2 + (((int64_t)calib_data->dig_P4) << 35);

    var1 = ((var1 * var1 * (int64_t)calib_data->dig_P3) >> 8) + ((var1 * (int64_t)calib_data->dig_P2) << 12);
    var1 = (((((int64_t)1) << 47) + var1)) * ((int64_t)calib_data->dig_P1) >> 33;

    if (var1 == 0)
    {
        return 0;   // avoid division by zero
    }

    pressure = 1048576 - adc_P;
    pressure = (((pressure << 31) - var2) * 3125) / var1;

    var1 = (((int64_t)calib_data->dig_P9) * (pressure >> 13) * (pressure >> 13)) >> 25;
    var2 = (((int64_t)calib_data->dig_P8) * pressure) >> 19;

    pressure = ((pressure + var1 + var2) >> 8) + (((int64_t)calib_data->dig_P7) << 4);

    actual_data->actual_pressure =  (uint32_t)pressure;
    return 1;
}

void Sensor_init_BMP280(void)
{
    /// Setting the sensor out of sleep mode
    bmp280_tx_buffer[0] = 0x27;
    Sensor_write_BMP280(&wakeup_transaction);

    // Reading chip ID
    uint8_t chip_id = bmp280_read_chip_id();
    if (chip_id != BMP280_CHIP_ID)
    {
        return;  // Not the expected BMP280 device
    }

    /// Reading the calibration registers
    Sensor_calibration_BMP280(&calibration_transaction, &calib_data);
}

void Sensor_Read_BMP280()
{
    uint8_t status = 0;
    /// Wait until measurement completes
    do
    {
        bmp280_sensor_read(&status_transaction);
        status = bmp280_rx_buffer[0];
    }
    while(status & (1 << 3));
	/// Reading the raw registers for Temperature and Pressure adc reading
    bmp280_sensor_read(&temperature_pressure_transaction);

    // Convert the received data to processed data
	temperature_pressure_processing(&calib_data, &raw_data , &actual_data);
}

void Sensor_write_BMP280(SPI_Transaction *transaction_structure)
{
    if (transaction_structure == NULL ||transaction_structure->device_pointer == NULL ||transaction_structure->tx_buffer == NULL ||transaction_structure->data_length == 0)
    {
        return;
    }

    SPI_Device *device_pointer = transaction_structure->device_pointer;
    uint8_t register_address = transaction_structure->register_address;

    /// STEP 1 - Send the CS bit low in the starting
    gpio_output_operations(device_pointer->gpio_ptr,device_pointer->cs_pin, SET_LOW);
    for (volatile int i = 0; i < 50; i++);

    /// STEP 2 - Set the Address to write mode
    spi_transfer(transaction_structure, (register_address & BMP280_SPI_WRITE_MASK));

    /// STEP 3 - Send the actual data
    for (uint32_t i = 0; i < transaction_structure->data_length; i++)
    {
        spi_transfer(transaction_structure,transaction_structure->tx_buffer[i]);
    }

    /// STEP 4 - Make the pin high
    gpio_output_operations(device_pointer->gpio_ptr,device_pointer->cs_pin, SET_HIGH);
}

static uint8_t bmp280_read_chip_id(void)
{
    bmp280_sensor_read(&chip_id_transaction);

    return bmp280_chip_id_buffer[0];
}
