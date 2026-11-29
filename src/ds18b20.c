/**
 * @file ds18b20.c
 * @brief Implementacao do driver DS18B20 para PIC24FJ256GB106/XC16.
 */

#include "ds18b20.h"
#include "user.h"

#if (DS18B20_PIN_CONFIGURED == 0U)
#error "Configure o pino DQ no bloco CONFIGURACAO DO PINO DQ de ds18b20.h."
#else

#ifndef FCY
#error "FCY deve ser definido antes do uso de libpic30.h. Verifique user.h."
#endif

/* ========================================================================== */
/* COMANDOS OFICIAIS                                                          */
/* ========================================================================== */

#define DS18B20_CMD_READ_ROM              0x33U
#define DS18B20_CMD_MATCH_ROM             0x55U
#define DS18B20_CMD_CONVERT_T             0x44U
#define DS18B20_CMD_WRITE_SCRATCHPAD      0x4EU
#define DS18B20_CMD_READ_SCRATCHPAD       0xBEU
#define DS18B20_CMD_READ_POWER_SUPPLY     0xB4U

/* ========================================================================== */
/* INDICES, MASCARAS E CRC                                                    */
/* ========================================================================== */

#define DS18B20_SP_TEMPERATURE_LSB        0U
#define DS18B20_SP_TEMPERATURE_MSB        1U
#define DS18B20_SP_TH                     2U
#define DS18B20_SP_TL                     3U
#define DS18B20_SP_CONFIGURATION          4U
#define DS18B20_SP_CRC                    8U

#define DS18B20_ROM_FAMILY_INDEX          0U
#define DS18B20_ROM_SERIAL_START_INDEX    1U
#define DS18B20_ROM_CRC_INDEX             7U
#define DS18B20_ROM_CRC_DATA_LENGTH       7U

#define DS18B20_CONFIG_RESERVED_PATTERN   0x1FU
#define DS18B20_CONFIG_RESOLUTION_MASK    0x60U
#define DS18B20_CONFIG_RESOLUTION_SHIFT   5U

#define DS18B20_RAW_MASK_9_BIT            0xFFF8U
#define DS18B20_RAW_MASK_10_BIT           0xFFFCU
#define DS18B20_RAW_MASK_11_BIT           0xFFFEU
#define DS18B20_RAW_MASK_12_BIT           0xFFFFU

#define DS18B20_CRC_REFLECTED_POLYNOMIAL  0x8CU
#define DS18B20_LSB_MASK                  0x01U
#define DS18B20_BITS_PER_BYTE             8U
#define DS18B20_SIGN_MASK                 0x8000U
#define DS18B20_UINT16_MODULUS            65536L
#define DS18B20_RAW_UNITS_PER_CELSIUS     16.0f

/* ========================================================================== */
/* TIMING DO DATASHEET                                                        */
/* ========================================================================== */

#define DS18B20_BUS_IDLE_CHECK_US         5U
#define DS18B20_RESET_LOW_US              500U
#define DS18B20_PRESENCE_SAMPLE_US        65U
#define DS18B20_RESET_HIGH_REMAINDER_US   420U

#define DS18B20_WRITE_0_LOW_US            65U
#define DS18B20_WRITE_1_LOW_US            5U
#define DS18B20_WRITE_1_HIGH_US           55U
#define DS18B20_READ_INIT_LOW_US          3U
#define DS18B20_READ_TO_SAMPLE_US         9U
#define DS18B20_READ_SLOT_REMAINDER_US    48U
#define DS18B20_RECOVERY_US               5U

#define DS18B20_CONVERSION_9_BIT_MAX_US   93750UL
#define DS18B20_CONVERSION_10_BIT_MAX_US  187500UL
#define DS18B20_CONVERSION_11_BIT_MAX_US  375000UL
#define DS18B20_CONVERSION_12_BIT_MAX_US  750000UL
#define DS18B20_TIMEOUT_MARGIN_MS         2U
#define DS18B20_POLL_INTERVAL_MS          1U
#define DS18B20_TIMING_CRITICAL_IPL       7U
#define DS18B20_MICROSECONDS_PER_MS       1000UL
#define DS18B20_ROUND_UP_TO_MS_BIAS       999UL

/* Macros, e nao funcoes, evitam que o overhead de chamada altere os slots
   quando o projeto for compilado sem otimizacao. */
#define PRV_DRIVE_LOW() do { DS18B20_DQ_LAT = 0; } while (0)
#define PRV_RELEASE_BUS() do { DS18B20_DQ_LAT = 1; } while (0)
#define PRV_READ_BUS() (DS18B20_DQ_PORT != 0)

/* ========================================================================== */
/* PROTOTIPOS PRIVADOS                                                        */
/* ========================================================================== */

static void prv_clear_state(ds18b20_t *sensor);
static ds18b20_status_t prv_reset_and_presence(void);
static void prv_write_bit(uint8_t bit_value);
static uint8_t prv_read_bit(void);
static void prv_write_byte(uint8_t data);
static uint8_t prv_read_byte(void);
static uint8_t prv_crc8(const uint8_t *data, uint8_t length);
static bool prv_resolution_is_valid(ds18b20_resolution_t resolution);
static ds18b20_resolution_t prv_resolution_from_config(uint8_t config);
static uint8_t prv_config_from_resolution(ds18b20_resolution_t resolution);
static uint16_t prv_conversion_timeout_ms(ds18b20_resolution_t resolution);
static ds18b20_status_t prv_read_rom(ds18b20_rom_t *rom);
static void prv_match_rom(const ds18b20_rom_t *rom);
static ds18b20_status_t prv_verify_external_power(const ds18b20_t *sensor);
static ds18b20_status_t prv_read_scratchpad(
    const ds18b20_t *sensor,
    uint8_t scratchpad[DS18B20_SCRATCHPAD_SIZE]);

/* ========================================================================== */
/* GPIO E TEMPORIZACAO                                                        */
/* ========================================================================== */

static void prv_clear_state(ds18b20_t *sensor)
{
    uint8_t index;

    sensor->rom.family_code = 0U;
    for (index = 0U; index < DS18B20_SERIAL_NUMBER_SIZE; index++)
    {
        sensor->rom.serial_number[index] = 0U;
    }
    sensor->rom.crc = 0U;
    sensor->resolution = DS18B20_RESOLUTION_12_BIT;
    sensor->initialized = false;
    sensor->conversion_in_progress = false;
    sensor->conversion_valid = false;
}

static ds18b20_status_t prv_reset_and_presence(void)
{
    uint16_t saved_ipl;
    bool presence_detected;

    PRV_RELEASE_BUS();
    __delay_us(DS18B20_BUS_IDLE_CHECK_US);

    if (!PRV_READ_BUS())
    {
        return DS18B20_BUS_ERROR;
    }

    /* Uma interrupcao durante este LOW apenas prolonga o reset. Isso e seguro
       porque esta biblioteca exige alimentacao externa, nao parasita. */
    PRV_DRIVE_LOW();
    __delay_us(DS18B20_RESET_LOW_US);

    /* Protege somente a liberacao e a janela critica de presence. */
    SET_AND_SAVE_CPU_IPL(saved_ipl, DS18B20_TIMING_CRITICAL_IPL);
    PRV_RELEASE_BUS();
    __delay_us(DS18B20_PRESENCE_SAMPLE_US);
    presence_detected = !PRV_READ_BUS();
    RESTORE_CPU_IPL(saved_ipl);

    /* Completa tRSTH >= 480 us antes de permitir o proximo slot. */
    __delay_us(DS18B20_RESET_HIGH_REMAINDER_US);

    if (!PRV_READ_BUS())
    {
        return DS18B20_BUS_ERROR;
    }

    if (!presence_detected)
    {
        return DS18B20_DEVICE_NOT_FOUND;
    }

    return DS18B20_OK;
}

static void prv_write_bit(uint8_t bit_value)
{
    uint16_t saved_ipl;

    SET_AND_SAVE_CPU_IPL(saved_ipl, DS18B20_TIMING_CRITICAL_IPL);

    PRV_DRIVE_LOW();

    if (bit_value != 0U)
    {
        __delay_us(DS18B20_WRITE_1_LOW_US);
        PRV_RELEASE_BUS();
        __delay_us(DS18B20_WRITE_1_HIGH_US);
    }
    else
    {
        __delay_us(DS18B20_WRITE_0_LOW_US);
        PRV_RELEASE_BUS();
    }

    RESTORE_CPU_IPL(saved_ipl);
    __delay_us(DS18B20_RECOVERY_US);
}

static uint8_t prv_read_bit(void)
{
    uint16_t saved_ipl;
    uint8_t bit_value;

    SET_AND_SAVE_CPU_IPL(saved_ipl, DS18B20_TIMING_CRITICAL_IPL);

    PRV_DRIVE_LOW();
    __delay_us(DS18B20_READ_INIT_LOW_US);
    PRV_RELEASE_BUS();
    __delay_us(DS18B20_READ_TO_SAMPLE_US);

    bit_value = PRV_READ_BUS() ? 1U : 0U;

    __delay_us(DS18B20_READ_SLOT_REMAINDER_US);
    RESTORE_CPU_IPL(saved_ipl);
    __delay_us(DS18B20_RECOVERY_US);

    return bit_value;
}

static void prv_write_byte(uint8_t data)
{
    uint8_t bit_index;

    for (bit_index = 0U; bit_index < DS18B20_BITS_PER_BYTE; bit_index++)
    {
        prv_write_bit(data & DS18B20_LSB_MASK);
        data >>= 1U;
    }
}

static uint8_t prv_read_byte(void)
{
    uint8_t bit_index;
    uint8_t data = 0U;

    for (bit_index = 0U; bit_index < DS18B20_BITS_PER_BYTE; bit_index++)
    {
        if (prv_read_bit() != 0U)
        {
            data |= (uint8_t)(1U << bit_index);
        }
    }

    return data;
}

/* ========================================================================== */
/* CRC, ROM E SCRATCHPAD                                                      */
/* ========================================================================== */

static uint8_t prv_crc8(const uint8_t *data, uint8_t length)
{
    uint8_t crc = 0U;
    uint8_t byte_index;
    uint8_t bit_index;

    for (byte_index = 0U; byte_index < length; byte_index++)
    {
        uint8_t current_byte = data[byte_index];

        for (bit_index = 0U; bit_index < DS18B20_BITS_PER_BYTE; bit_index++)
        {
            uint8_t mix = (uint8_t)((crc ^ current_byte) & DS18B20_LSB_MASK);

            crc >>= 1U;
            if (mix != 0U)
            {
                crc ^= DS18B20_CRC_REFLECTED_POLYNOMIAL;
            }

            current_byte >>= 1U;
        }
    }

    return crc;
}

static bool prv_resolution_is_valid(ds18b20_resolution_t resolution)
{
    return ((resolution >= DS18B20_RESOLUTION_9_BIT) &&
            (resolution <= DS18B20_RESOLUTION_12_BIT));
}

static ds18b20_resolution_t prv_resolution_from_config(uint8_t config)
{
    return (ds18b20_resolution_t)(
        (config & DS18B20_CONFIG_RESOLUTION_MASK) >>
        DS18B20_CONFIG_RESOLUTION_SHIFT);
}

static uint8_t prv_config_from_resolution(ds18b20_resolution_t resolution)
{
    return (uint8_t)(DS18B20_CONFIG_RESERVED_PATTERN |
                     ((uint8_t)resolution <<
                      DS18B20_CONFIG_RESOLUTION_SHIFT));
}

static uint16_t prv_conversion_timeout_ms(ds18b20_resolution_t resolution)
{
    uint32_t maximum_us;

    switch (resolution)
    {
        case DS18B20_RESOLUTION_9_BIT:
            maximum_us = DS18B20_CONVERSION_9_BIT_MAX_US;
            break;

        case DS18B20_RESOLUTION_10_BIT:
            maximum_us = DS18B20_CONVERSION_10_BIT_MAX_US;
            break;

        case DS18B20_RESOLUTION_11_BIT:
            maximum_us = DS18B20_CONVERSION_11_BIT_MAX_US;
            break;

        case DS18B20_RESOLUTION_12_BIT:
        default:
            maximum_us = DS18B20_CONVERSION_12_BIT_MAX_US;
            break;
    }

    return (uint16_t)(((maximum_us + DS18B20_ROUND_UP_TO_MS_BIAS) /
                       DS18B20_MICROSECONDS_PER_MS) +
                      DS18B20_TIMEOUT_MARGIN_MS);
}

static ds18b20_status_t prv_read_rom(ds18b20_rom_t *rom)
{
    ds18b20_status_t status;
    uint8_t received[DS18B20_ROM_SIZE];
    uint8_t index;

    status = prv_reset_and_presence();
    if (status != DS18B20_OK)
    {
        return status;
    }

    prv_write_byte(DS18B20_CMD_READ_ROM);

    for (index = 0U; index < DS18B20_ROM_SIZE; index++)
    {
        received[index] = prv_read_byte();
    }

    if (prv_crc8(received, DS18B20_ROM_CRC_DATA_LENGTH) !=
        received[DS18B20_ROM_CRC_INDEX])
    {
        return DS18B20_CRC_ERROR;
    }

    if (received[DS18B20_ROM_FAMILY_INDEX] != DS18B20_FAMILY_CODE)
    {
        return DS18B20_UNSUPPORTED_DEVICE;
    }

    rom->family_code = received[DS18B20_ROM_FAMILY_INDEX];
    for (index = 0U; index < DS18B20_SERIAL_NUMBER_SIZE; index++)
    {
        rom->serial_number[index] =
            received[index + DS18B20_ROM_SERIAL_START_INDEX];
    }
    rom->crc = received[DS18B20_ROM_CRC_INDEX];

    return DS18B20_OK;
}

static void prv_match_rom(const ds18b20_rom_t *rom)
{
    uint8_t index;

    prv_write_byte(DS18B20_CMD_MATCH_ROM);
    prv_write_byte(rom->family_code);

    for (index = 0U; index < DS18B20_SERIAL_NUMBER_SIZE; index++)
    {
        prv_write_byte(rom->serial_number[index]);
    }

    prv_write_byte(rom->crc);
}

static ds18b20_status_t prv_verify_external_power(const ds18b20_t *sensor)
{
    ds18b20_status_t status;

    status = prv_reset_and_presence();
    if (status != DS18B20_OK)
    {
        return status;
    }

    prv_match_rom(&sensor->rom);
    prv_write_byte(DS18B20_CMD_READ_POWER_SUPPLY);

    if (prv_read_bit() == 0U)
    {
        return DS18B20_UNSUPPORTED_POWER_MODE;
    }

    return DS18B20_OK;
}

static ds18b20_status_t prv_read_scratchpad(
    const ds18b20_t *sensor,
    uint8_t scratchpad[DS18B20_SCRATCHPAD_SIZE])
{
    ds18b20_status_t status;
    uint8_t index;

    status = prv_reset_and_presence();
    if (status != DS18B20_OK)
    {
        return status;
    }

    prv_match_rom(&sensor->rom);
    prv_write_byte(DS18B20_CMD_READ_SCRATCHPAD);

    for (index = 0U; index < DS18B20_SCRATCHPAD_SIZE; index++)
    {
        scratchpad[index] = prv_read_byte();
    }

    if (prv_crc8(scratchpad, DS18B20_SP_CRC) !=
        scratchpad[DS18B20_SP_CRC])
    {
        return DS18B20_CRC_ERROR;
    }

    return DS18B20_OK;
}

/* ========================================================================== */
/* API PUBLICA                                                                */
/* ========================================================================== */

ds18b20_status_t DS18B20_Init(ds18b20_t *sensor)
{
    ds18b20_status_t status;
    uint8_t scratchpad[DS18B20_SCRATCHPAD_SIZE];

    if (sensor == NULL)
    {
        return DS18B20_NULL_POINTER;
    }

    prv_clear_state(sensor);

    /* Sequencia sem glitch: o pino permanece como entrada ate ODC e LAT
       estarem preparados para representar o estado liberado. */
    DS18B20_DQ_TRIS = 1;
    DS18B20_DQ_CONFIG_DIGITAL();
    DS18B20_DQ_LAT = 1;
    DS18B20_DQ_ODC = 1;
    DS18B20_DQ_TRIS = 0;

    PRV_RELEASE_BUS();
    __delay_us(DS18B20_BUS_IDLE_CHECK_US);
    if (!PRV_READ_BUS())
    {
        return DS18B20_BUS_ERROR;
    }

    status = prv_read_rom(&sensor->rom);
    if (status != DS18B20_OK)
    {
        prv_clear_state(sensor);
        return status;
    }

    status = prv_verify_external_power(sensor);
    if (status != DS18B20_OK)
    {
        prv_clear_state(sensor);
        return status;
    }

    status = prv_read_scratchpad(sensor, scratchpad);
    if (status != DS18B20_OK)
    {
        prv_clear_state(sensor);
        return status;
    }

    sensor->resolution = prv_resolution_from_config(
        scratchpad[DS18B20_SP_CONFIGURATION]);
    sensor->conversion_in_progress = false;
    sensor->conversion_valid = false;
    sensor->initialized = true;

    return DS18B20_OK;
}

ds18b20_status_t DS18B20_Reset(ds18b20_t *sensor)
{
    if (sensor == NULL)
    {
        return DS18B20_NULL_POINTER;
    }

    if (!sensor->initialized)
    {
        return DS18B20_NOT_INITIALIZED;
    }

    sensor->conversion_in_progress = false;
    sensor->conversion_valid = false;

    return prv_reset_and_presence();
}

ds18b20_status_t DS18B20_IsPresent(ds18b20_t *sensor, bool *present)
{
    ds18b20_status_t status;

    if ((sensor == NULL) || (present == NULL))
    {
        return DS18B20_NULL_POINTER;
    }

    if (!sensor->initialized)
    {
        return DS18B20_NOT_INITIALIZED;
    }

    sensor->conversion_in_progress = false;
    sensor->conversion_valid = false;
    *present = false;

    status = prv_reset_and_presence();
    if (status == DS18B20_DEVICE_NOT_FOUND)
    {
        return DS18B20_OK;
    }

    if (status != DS18B20_OK)
    {
        return status;
    }

    *present = true;
    return DS18B20_OK;
}

ds18b20_status_t DS18B20_StartConversion(ds18b20_t *sensor)
{
    ds18b20_status_t status;

    if (sensor == NULL)
    {
        return DS18B20_NULL_POINTER;
    }

    if (!sensor->initialized)
    {
        return DS18B20_NOT_INITIALIZED;
    }

    if (sensor->conversion_in_progress)
    {
        return DS18B20_BUSY;
    }

    status = prv_reset_and_presence();
    if (status != DS18B20_OK)
    {
        sensor->conversion_valid = false;
        return status;
    }

    prv_match_rom(&sensor->rom);
    prv_write_byte(DS18B20_CMD_CONVERT_T);

    sensor->conversion_in_progress = true;
    sensor->conversion_valid = false;

    return DS18B20_OK;
}

ds18b20_status_t DS18B20_IsConversionComplete(ds18b20_t *sensor,
                                               bool *complete)
{
    if ((sensor == NULL) || (complete == NULL))
    {
        return DS18B20_NULL_POINTER;
    }

    if (!sensor->initialized)
    {
        return DS18B20_NOT_INITIALIZED;
    }

    if (!sensor->conversion_in_progress)
    {
        *complete = sensor->conversion_valid;
        return sensor->conversion_valid ? DS18B20_OK : DS18B20_NOT_READY;
    }

    if (prv_read_bit() != 0U)
    {
        sensor->conversion_in_progress = false;
        sensor->conversion_valid = true;
        *complete = true;
    }
    else
    {
        *complete = false;
    }

    return DS18B20_OK;
}

ds18b20_status_t DS18B20_ReadScratchpad(
    ds18b20_t *sensor,
    uint8_t scratchpad[DS18B20_SCRATCHPAD_SIZE])
{
    ds18b20_status_t status;
    uint8_t validated_scratchpad[DS18B20_SCRATCHPAD_SIZE];
    uint8_t index;

    if ((sensor == NULL) || (scratchpad == NULL))
    {
        return DS18B20_NULL_POINTER;
    }

    if (!sensor->initialized)
    {
        return DS18B20_NOT_INITIALIZED;
    }

    if (sensor->conversion_in_progress)
    {
        return DS18B20_BUSY;
    }

    status = prv_read_scratchpad(sensor, validated_scratchpad);
    if (status != DS18B20_OK)
    {
        sensor->conversion_valid = false;
        return status;
    }

    for (index = 0U; index < DS18B20_SCRATCHPAD_SIZE; index++)
    {
        scratchpad[index] = validated_scratchpad[index];
    }

    sensor->resolution = prv_resolution_from_config(
        validated_scratchpad[DS18B20_SP_CONFIGURATION]);

    return DS18B20_OK;
}

ds18b20_status_t DS18B20_ReadRawTemperature(ds18b20_t *sensor,
                                             int16_t *raw_temperature)
{
    ds18b20_status_t status;
    uint8_t scratchpad[DS18B20_SCRATCHPAD_SIZE];
    uint16_t packed_temperature;
    uint16_t valid_bits_mask;
    int32_t signed_temperature;
    ds18b20_resolution_t resolution;

    if ((sensor == NULL) || (raw_temperature == NULL))
    {
        return DS18B20_NULL_POINTER;
    }

    if (!sensor->initialized)
    {
        return DS18B20_NOT_INITIALIZED;
    }

    if (sensor->conversion_in_progress)
    {
        return DS18B20_BUSY;
    }

    if (!sensor->conversion_valid)
    {
        return DS18B20_NOT_READY;
    }

    status = DS18B20_ReadScratchpad(sensor, scratchpad);
    if (status != DS18B20_OK)
    {
        return status;
    }

    resolution = prv_resolution_from_config(
        scratchpad[DS18B20_SP_CONFIGURATION]);

    switch (resolution)
    {
        case DS18B20_RESOLUTION_9_BIT:
            valid_bits_mask = DS18B20_RAW_MASK_9_BIT;
            break;

        case DS18B20_RESOLUTION_10_BIT:
            valid_bits_mask = DS18B20_RAW_MASK_10_BIT;
            break;

        case DS18B20_RESOLUTION_11_BIT:
            valid_bits_mask = DS18B20_RAW_MASK_11_BIT;
            break;

        case DS18B20_RESOLUTION_12_BIT:
        default:
            valid_bits_mask = DS18B20_RAW_MASK_12_BIT;
            break;
    }

    packed_temperature =
        (uint16_t)scratchpad[DS18B20_SP_TEMPERATURE_LSB] |
        ((uint16_t)scratchpad[DS18B20_SP_TEMPERATURE_MSB] << 8U);

    packed_temperature &= valid_bits_mask;

    /* Conversao explicita de complemento de dois, sem depender de cast
       implementation-defined quando o bit de sinal estiver ativo. */
    if ((packed_temperature & DS18B20_SIGN_MASK) != 0U)
    {
        signed_temperature =
            (int32_t)packed_temperature - DS18B20_UINT16_MODULUS;
    }
    else
    {
        signed_temperature = (int32_t)packed_temperature;
    }

    *raw_temperature = (int16_t)signed_temperature;

    return DS18B20_OK;
}

ds18b20_status_t DS18B20_ReadTemperature(ds18b20_t *sensor,
                                          float *temperature_c)
{
    ds18b20_status_t status;
    int16_t raw_temperature;
    float converted_temperature;

    if (temperature_c == NULL)
    {
        return DS18B20_NULL_POINTER;
    }

    status = DS18B20_ReadRawTemperature(sensor, &raw_temperature);
    if (status != DS18B20_OK)
    {
        return status;
    }

    converted_temperature =
        (float)raw_temperature / DS18B20_RAW_UNITS_PER_CELSIUS;
    *temperature_c = converted_temperature;

    return DS18B20_OK;
}

ds18b20_status_t DS18B20_ReadTemperatureBlocking(ds18b20_t *sensor,
                                                  float *temperature_c)
{
    ds18b20_status_t status;
    uint16_t elapsed_ms;
    uint16_t timeout_ms;
    bool complete;

    if ((sensor == NULL) || (temperature_c == NULL))
    {
        return DS18B20_NULL_POINTER;
    }

    if (!sensor->initialized)
    {
        return DS18B20_NOT_INITIALIZED;
    }

    status = DS18B20_StartConversion(sensor);
    if (status != DS18B20_OK)
    {
        return status;
    }

    timeout_ms = prv_conversion_timeout_ms(sensor->resolution);

    for (elapsed_ms = 0U; elapsed_ms <= timeout_ms; elapsed_ms++)
    {
        status = DS18B20_IsConversionComplete(sensor, &complete);
        if (status != DS18B20_OK)
        {
            sensor->conversion_in_progress = false;
            sensor->conversion_valid = false;
            return status;
        }

        if (complete)
        {
            return DS18B20_ReadTemperature(sensor, temperature_c);
        }

        if (elapsed_ms < timeout_ms)
        {
            __delay_ms(DS18B20_POLL_INTERVAL_MS);
        }
    }

    sensor->conversion_in_progress = false;
    sensor->conversion_valid = false;

    /* Depois do limite oficial, um reset diferencia timeout de falha fisica. */
    status = prv_reset_and_presence();
    if (status != DS18B20_OK)
    {
        return status;
    }

    return DS18B20_TIMEOUT;
}

ds18b20_status_t DS18B20_SetResolution(ds18b20_t *sensor,
                                        ds18b20_resolution_t resolution)
{
    ds18b20_status_t status;
    uint8_t scratchpad[DS18B20_SCRATCHPAD_SIZE];
    uint8_t new_configuration;

    if (sensor == NULL)
    {
        return DS18B20_NULL_POINTER;
    }

    if (!sensor->initialized)
    {
        return DS18B20_NOT_INITIALIZED;
    }

    if (!prv_resolution_is_valid(resolution))
    {
        return DS18B20_INVALID_PARAMETER;
    }

    if (sensor->conversion_in_progress)
    {
        return DS18B20_BUSY;
    }

    status = prv_read_scratchpad(sensor, scratchpad);
    if (status != DS18B20_OK)
    {
        sensor->conversion_valid = false;
        return status;
    }

    new_configuration = prv_config_from_resolution(resolution);

    status = prv_reset_and_presence();
    if (status != DS18B20_OK)
    {
        sensor->conversion_valid = false;
        return status;
    }

    prv_match_rom(&sensor->rom);
    prv_write_byte(DS18B20_CMD_WRITE_SCRATCHPAD);
    prv_write_byte(scratchpad[DS18B20_SP_TH]);
    prv_write_byte(scratchpad[DS18B20_SP_TL]);
    prv_write_byte(new_configuration);

    /* Se a verificacao falhar, 12 bits fornece o timeout mais conservador. */
    sensor->resolution = DS18B20_RESOLUTION_12_BIT;
    sensor->conversion_valid = false;

    status = prv_read_scratchpad(sensor, scratchpad);
    if (status != DS18B20_OK)
    {
        return status;
    }

    if ((scratchpad[DS18B20_SP_CONFIGURATION] &
         DS18B20_CONFIG_RESOLUTION_MASK) !=
        (new_configuration & DS18B20_CONFIG_RESOLUTION_MASK))
    {
        return DS18B20_ERROR;
    }

    sensor->resolution = resolution;
    return DS18B20_OK;
}

ds18b20_status_t DS18B20_CalculateCRC(const uint8_t *data,
                                       uint8_t length,
                                       uint8_t *calculated_crc)
{
    if ((data == NULL) || (calculated_crc == NULL))
    {
        return DS18B20_NULL_POINTER;
    }

    if (length == 0U)
    {
        return DS18B20_INVALID_PARAMETER;
    }

    *calculated_crc = prv_crc8(data, length);
    return DS18B20_OK;
}

ds18b20_status_t DS18B20_VerifyCRC(const uint8_t *data,
                                    uint8_t length,
                                    uint8_t expected_crc,
                                    bool *valid)
{
    uint8_t calculated_crc;
    ds18b20_status_t status;

    if (valid == NULL)
    {
        return DS18B20_NULL_POINTER;
    }

    *valid = false;

    status = DS18B20_CalculateCRC(data, length, &calculated_crc);
    if (status != DS18B20_OK)
    {
        return status;
    }

    *valid = (calculated_crc == expected_crc);
    return DS18B20_OK;
}

#endif /* DS18B20_PIN_CONFIGURED */
