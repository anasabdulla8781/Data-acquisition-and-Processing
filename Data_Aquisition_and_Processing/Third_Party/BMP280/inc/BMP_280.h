
/*
 * BMP_280.h
 *
 * Created on: Mar 3, 2026
 * Author: ANAS
 */

#ifndef BMP280_INC_BMP_280_H_
#define BMP280_INC_BMP_280_H_

#include <stdint.h>

/* =========================================================
 * BMP280 Calibration Structure
 * ========================================================= */

typedef struct
{
    /* Temperature calibration parameters */
    uint16_t dig_T1;
    int16_t  dig_T2;
    int16_t  dig_T3;

    /* Pressure calibration parameters */
    uint16_t dig_P1;
    int16_t  dig_P2;
    int16_t  dig_P3;
    int16_t  dig_P4;
    int16_t  dig_P5;
    int16_t  dig_P6;
    int16_t  dig_P7;
    int16_t  dig_P8;
    int16_t  dig_P9;
} calibration_structure;

/* =========================================================
 * Raw Measurement Structure
 * ========================================================= */

typedef struct
{
    int32_t raw_temp;
    int32_t raw_pressure;
} raw_measrement_structure;

/* =========================================================
 * Processed Measurement Structure
 * ========================================================= */

typedef struct
{
    int32_t actual_temp;
    int32_t actual_pressure;
} processed_measrement_structure;

/* =========================================================
 * BMP280 Register Definitions
 * ========================================================= */

/* Status and control registers */
#define BMP280_STATUS_REG             	0xF3U
#define BMP280_CTRL_MEAS_REG          	0xF4U

/* Calibration registers */
#define BMP280_CALIBERATION_REG_START 	0x88U

/* Raw measurement registers */
#define BMP280_RAW_TEMP_PRESSURE      	0xF7U

/* SPI read/write masks */
#define BMP280_SPI_READ_MASK          	0x80U
#define BMP280_SPI_WRITE_MASK        	0x7FU

/* Chip ID register and inside content*/
#define BMP280_CHIP_ID_REG    			0xD0U
#define BMP280_CHIP_ID        			0x58U

/* =========================================================
 * Buffer Configuration
 * ========================================================= */

#define BMP280_RX_BUFFER_SIZE         32U
#define BMP280_TX_BUFFER_SIZE         10U

/* =========================================================
 * Public Function Declarations
 * ========================================================= */

/* Sensor initialization */
void Sensor_init_BMP280(void);
/* Read temperature and pressure */
void Sensor_Read_BMP280(void);


#endif /* BMP280_INC_BMP_280_H_ */
