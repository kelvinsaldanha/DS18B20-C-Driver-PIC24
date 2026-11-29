/**
 * @file ds18b20.h
 * @brief Bare-metal driver for a DS18B20 sensor on the PIC24FJ256GB106.
 *
 * The library implements the 1-Wire protocol over GPIO, validates the
 * scratchpad CRC, and provides both blocking and non-blocking temperature
 * conversion.
 *
 * Intended wiring: VDD at 3.3 V, common GND, and a 4.7 kOhm pull-up
 * resistor between DQ and 3.3 V.
 *
 * @note This version supports a single externally powered DS18B20 via VDD.
 * @warning Parasitic power and strong pull-up are not supported.
 */

#ifndef DS18B20_H
#define DS18B20_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================== */
/* DQ PIN CONFIGURATION                                                       */
/* ========================================================================== */

/**
 * @brief Indicates whether the DQ pin has already been configured.
 *
 * DQ is connected to RD5 of the PIC24FJ256GB106, in open-drain mode.
 * RD5 is digital; the additional digital configuration can be left empty.
 *
 * @code
 * #define DS18B20_PIN_CONFIGURED 1U
 * #define DS18B20_DQ_TRIS        TRISDbits.TRISD5
 * #define DS18B20_DQ_LAT         LATDbits.LATD5
 * #define DS18B20_DQ_PORT        PORTDbits.RD5
 * #define DS18B20_DQ_ODC         ODCDbits.ODD5
 * @endcode
 *
 * For an exclusively digital pin, DS18B20_DQ_CONFIG_DIGITAL() can use the
 * default empty implementation.
 */
#ifndef DS18B20_PIN_CONFIGURED
#define DS18B20_PIN_CONFIGURED 1U
#endif

#if DS18B20_PIN_CONFIGURED

#ifndef DS18B20_DQ_TRIS
#define DS18B20_DQ_TRIS TRISDbits.TRISD5
#endif

#ifndef DS18B20_DQ_LAT
#define DS18B20_DQ_LAT LATDbits.LATD5
#endif

#ifndef DS18B20_DQ_PORT
#define DS18B20_DQ_PORT PORTDbits.RD5
#endif

#ifndef DS18B20_DQ_ODC
#define DS18B20_DQ_ODC ODCDbits.ODD5
#endif

#endif /* DS18B20_PIN_CONFIGURED */

#ifndef DS18B20_DQ_CONFIG_DIGITAL
#define DS18B20_DQ_CONFIG_DIGITAL() do { } while (0)
#endif

/* ========================================================================== */
/* PUBLIC CONSTANTS                                                           */
/* ========================================================================== */

#define DS18B20_ROM_SIZE           8U
#define DS18B20_SERIAL_NUMBER_SIZE 6U
#define DS18B20_SCRATCHPAD_SIZE    9U
#define DS18B20_FAMILY_CODE        0x28U

/**
 * @brief Library return codes.
 */
typedef enum
{
    DS18B20_OK = 0,
    DS18B20_ERROR,
    DS18B20_INVALID_PARAMETER,
    DS18B20_TIMEOUT,
    DS18B20_DEVICE_NOT_FOUND,
    DS18B20_CRC_ERROR,
    DS18B20_BUS_ERROR,
    DS18B20_NOT_INITIALIZED,
    DS18B20_NULL_POINTER,
    DS18B20_BUSY,
    DS18B20_NOT_READY,
    DS18B20_UNSUPPORTED_DEVICE,
    DS18B20_UNSUPPORTED_POWER_MODE
} ds18b20_status_t;

/**
 * @brief Configurable thermometer resolution.
 *
 * The numeric values map directly to the R1:R0 bits of the DS18B20
 * configuration byte.
 */
typedef enum
{
    DS18B20_RESOLUTION_9_BIT = 0,
    DS18B20_RESOLUTION_10_BIT,
    DS18B20_RESOLUTION_11_BIT,
    DS18B20_RESOLUTION_12_BIT
} ds18b20_resolution_t;

/**
 * @brief 64-bit ROM Code of the DS18B20.
 */
typedef struct
{
    uint8_t family_code;
    uint8_t serial_number[DS18B20_SERIAL_NUMBER_SIZE];
    uint8_t crc;
} ds18b20_rom_t;

/**
 * @brief State of a driver instance.
 *
 * Fields are public to allow inspection during debugging, but must only be
 * modified by the DS18B20_ functions.
 */
typedef struct
{
    ds18b20_rom_t rom;
    ds18b20_resolution_t resolution;
    bool initialized;
    bool conversion_in_progress;
    bool conversion_valid;
} ds18b20_t;

/* ========================================================================== */
/* PUBLIC API                                                                 */
/* ========================================================================== */

/**
 * @brief Initializes the GPIO and identifies the single DS18B20 on the bus.
 *
 * Reads the ROM Code, validates its CRC and family code, confirms external
 * power, and identifies the current resolution from the scratchpad.
 *
 * @param[out] sensor Instance that will receive the driver state.
 * @return DS18B20_OK on success or a specific error code.
 * @note The power-on temperature (+85 degrees Celsius) is not marked as a
 *       valid conversion.
 * @warning The DQ pin must be configured at the top of this file.
 */
ds18b20_status_t DS18B20_Init(ds18b20_t *sensor);

/**
 * @brief Performs a 1-Wire reset and checks for a presence pulse.
 *
 * @param[in,out] sensor Initialized instance.
 * @return DS18B20_OK, DS18B20_DEVICE_NOT_FOUND, DS18B20_BUS_ERROR, or a
 *         state/parameter error.
 * @note Invalidates any ongoing conversion or previous result.
 * @warning Do not call during an operation of another device on the same bus.
 */
ds18b20_status_t DS18B20_Reset(ds18b20_t *sensor);

/**
 * @brief Checks whether a device is responding to the 1-Wire reset.
 *
 * @param[in,out] sensor Initialized instance.
 * @param[out] present Set to true when a valid presence pulse is read.
 * @return DS18B20_OK when the bus was evaluated, or DS18B20_BUS_ERROR if the
 *         bus is stuck LOW.
 * @note A missing sensor is reported via present=false, without turning the
 *       query into an execution error.
 * @warning The query invalidates the previous conversion state.
 */
ds18b20_status_t DS18B20_IsPresent(ds18b20_t *sensor, bool *present);

/**
 * @brief Starts a temperature conversion without blocking the program.
 *
 * @param[in,out] sensor Initialized instance.
 * @return DS18B20_OK or an error code.
 * @note Use DS18B20_IsConversionComplete() before reading the temperature.
 */
ds18b20_status_t DS18B20_StartConversion(ds18b20_t *sensor);

/**
 * @brief Queries the conversion completion bit.
 *
 * @param[in,out] sensor Initialized instance.
 * @param[out] complete Set to true when the conversion is complete.
 * @return DS18B20_OK, DS18B20_NOT_READY, or an error code.
 * @note The function performs only one read slot and does not wait for the
 *       conversion.
 */
ds18b20_status_t DS18B20_IsConversionComplete(ds18b20_t *sensor,
                                               bool *complete);

/**
 * @brief Reads the nine scratchpad bytes and validates their CRC.
 *
 * @param[in,out] sensor Initialized instance.
 * @param[out] scratchpad Buffer with at least DS18B20_SCRATCHPAD_SIZE bytes.
 * @return DS18B20_OK or an error code, including DS18B20_CRC_ERROR.
 * @note The output buffer is only modified after a valid CRC.
 * @warning Cannot be called while a conversion is in progress.
 */
ds18b20_status_t DS18B20_ReadScratchpad(
    ds18b20_t *sensor,
    uint8_t scratchpad[DS18B20_SCRATCHPAD_SIZE]);

/**
 * @brief Reads the last valid conversion in the sensor's raw format.
 *
 * @param[in,out] sensor Initialized instance.
 * @param[out] raw_temperature Signed value in 1/16 degree Celsius units.
 * @return DS18B20_OK or an error code.
 * @note Undefined bits from 9, 10, and 11-bit resolutions are zeroed.
 */
ds18b20_status_t DS18B20_ReadRawTemperature(ds18b20_t *sensor,
                                             int16_t *raw_temperature);

/**
 * @brief Reads the last valid conversion in degrees Celsius.
 *
 * @param[in,out] sensor Initialized instance.
 * @param[out] temperature_c Temperature in degrees Celsius.
 * @return DS18B20_OK or an error code.
 * @note This function does not start a new conversion and does not block for
 *       hundreds of milliseconds.
 */
ds18b20_status_t DS18B20_ReadTemperature(ds18b20_t *sensor,
                                          float *temperature_c);

/**
 * @brief Performs a complete blocking measurement with a timeout.
 *
 * @param[in,out] sensor Initialized instance.
 * @param[out] temperature_c Temperature in degrees Celsius.
 * @return DS18B20_OK or an error code, including DS18B20_TIMEOUT.
 * @note The timeout is derived from the configured resolution.
 * @warning During the wait, the PIC keeps servicing interrupts, but this
 *          function blocks the main flow.
 */
ds18b20_status_t DS18B20_ReadTemperatureBlocking(ds18b20_t *sensor,
                                                  float *temperature_c);

/**
 * @brief Changes the resolution in the DS18B20 scratchpad.
 *
 * @param[in,out] sensor Initialized instance.
 * @param[in] resolution New resolution.
 * @return DS18B20_OK or an error code.
 * @note TH and TL are preserved. The configuration is not automatically
 *       copied to EEPROM, avoiding wear from repeated writes.
 */
ds18b20_status_t DS18B20_SetResolution(ds18b20_t *sensor,
                                        ds18b20_resolution_t resolution);

/**
 * @brief Computes the Maxim/Dallas CRC-8 of a data block.
 *
 * @param[in] data Data processed LSB first.
 * @param[in] length Number of bytes.
 * @param[out] calculated_crc Computed CRC.
 * @return DS18B20_OK or a parameter/pointer error.
 */
ds18b20_status_t DS18B20_CalculateCRC(const uint8_t *data,
                                       uint8_t length,
                                       uint8_t *calculated_crc);

/**
 * @brief Compares the computed CRC with a received CRC.
 *
 * @param[in] data Data protected by the CRC.
 * @param[in] length Number of protected bytes.
 * @param[in] expected_crc CRC received from the device.
 * @param[out] valid Set to true when the CRCs match.
 * @return DS18B20_OK or a parameter/pointer error.
 */
ds18b20_status_t DS18B20_VerifyCRC(const uint8_t *data,
                                    uint8_t length,
                                    uint8_t expected_crc,
                                    bool *valid);

#ifdef __cplusplus
}
#endif

#endif /* DS18B20_H */
