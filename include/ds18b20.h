/**
 * @file ds18b20.h
 * @brief Driver bare-metal para um sensor DS18B20 no PIC24FJ256GB106.
 *
 * A biblioteca implementa o protocolo 1-Wire por GPIO, valida o CRC do
 * scratchpad e oferece conversao de temperatura bloqueante e nao bloqueante.
 *
 * Ligacao prevista: VDD em 3,3 V, GND comum e resistor pull-up de 4,7 kOhms
 * entre DQ e 3,3 V.
 *
 * @note Esta versao suporta um unico DS18B20, alimentado externamente por VDD.
 * @warning Alimentacao parasita e strong pull-up nao sao suportados.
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
/* CONFIGURACAO DO PINO DQ                                                    */
/* ========================================================================== */

/**
 * @brief Indica se o pino DQ ja foi configurado.
 *
 * DQ conectado a RD5 do PIC24FJ256GB106, em modo open-drain.
 * RD5 e digital; a configuracao digital adicional pode permanecer vazia.
 *
 * @code
 * #define DS18B20_PIN_CONFIGURED 1U
 * #define DS18B20_DQ_TRIS        TRISDbits.TRISD5
 * #define DS18B20_DQ_LAT         LATDbits.LATD5
 * #define DS18B20_DQ_PORT        PORTDbits.RD5
 * #define DS18B20_DQ_ODC         ODCDbits.ODD5
 * @endcode
 *
 * Para um pino exclusivamente digital, DS18B20_DQ_CONFIG_DIGITAL() pode ficar
 * com a implementacao vazia padrao.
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
/* CONSTANTES PUBLICAS                                                        */
/* ========================================================================== */

#define DS18B20_ROM_SIZE           8U
#define DS18B20_SERIAL_NUMBER_SIZE 6U
#define DS18B20_SCRATCHPAD_SIZE    9U
#define DS18B20_FAMILY_CODE        0x28U

/**
 * @brief Codigos de retorno da biblioteca.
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
 * @brief Resolucao configuravel do termometro.
 *
 * Os valores numericos correspondem diretamente aos bits R1:R0 do byte de
 * configuracao do DS18B20.
 */
typedef enum
{
    DS18B20_RESOLUTION_9_BIT = 0,
    DS18B20_RESOLUTION_10_BIT,
    DS18B20_RESOLUTION_11_BIT,
    DS18B20_RESOLUTION_12_BIT
} ds18b20_resolution_t;

/**
 * @brief ROM Code de 64 bits do DS18B20.
 */
typedef struct
{
    uint8_t family_code;
    uint8_t serial_number[DS18B20_SERIAL_NUMBER_SIZE];
    uint8_t crc;
} ds18b20_rom_t;

/**
 * @brief Estado de uma instancia do driver.
 *
 * Os campos sao publicos para permitir inspecao durante depuracao, mas devem
 * ser modificados somente pelas funcoes DS18B20_.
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
/* API PUBLICA                                                                */
/* ========================================================================== */

/**
 * @brief Inicializa o GPIO e identifica o unico DS18B20 do barramento.
 *
 * Le o ROM Code, valida seu CRC e family code, confirma alimentacao externa e
 * identifica a resolucao atual pelo scratchpad.
 *
 * @param[out] sensor Instancia que recebera o estado do driver.
 * @return DS18B20_OK em caso de sucesso ou um codigo de erro especifico.
 * @note A temperatura de power-on (+85 graus Celsius) nao e marcada como uma
 *       conversao valida.
 * @warning O pino DQ precisa estar configurado no inicio deste arquivo.
 */
ds18b20_status_t DS18B20_Init(ds18b20_t *sensor);

/**
 * @brief Executa reset 1-Wire e verifica o presence pulse.
 *
 * @param[in,out] sensor Instancia inicializada.
 * @return DS18B20_OK, DS18B20_DEVICE_NOT_FOUND, DS18B20_BUS_ERROR ou erro de
 *         estado/parametro.
 * @note Invalida qualquer conversao em andamento ou resultado anterior.
 * @warning Nao chamar durante uma operacao de outro dispositivo no mesmo
 *          barramento.
 */
ds18b20_status_t DS18B20_Reset(ds18b20_t *sensor);

/**
 * @brief Verifica se existe um dispositivo respondendo ao reset 1-Wire.
 *
 * @param[in,out] sensor Instancia inicializada.
 * @param[out] present Recebe true quando um presence pulse valido for lido.
 * @return DS18B20_OK quando o barramento foi avaliado ou DS18B20_BUS_ERROR em
 *         caso de barramento preso em LOW.
 * @note Sensor ausente e informado por present=false, sem transformar a
 *       consulta em erro de execucao.
 * @warning A consulta invalida o estado de conversao anterior.
 */
ds18b20_status_t DS18B20_IsPresent(ds18b20_t *sensor, bool *present);

/**
 * @brief Inicia uma conversao de temperatura sem bloquear o programa.
 *
 * @param[in,out] sensor Instancia inicializada.
 * @return DS18B20_OK ou um codigo de erro.
 * @note Use DS18B20_IsConversionComplete() antes de ler a temperatura.
 */
ds18b20_status_t DS18B20_StartConversion(ds18b20_t *sensor);

/**
 * @brief Consulta o bit de conclusao da conversao.
 *
 * @param[in,out] sensor Instancia inicializada.
 * @param[out] complete Recebe true quando a conversao estiver concluida.
 * @return DS18B20_OK, DS18B20_NOT_READY ou um codigo de erro.
 * @note A funcao executa apenas um read slot e nao aguarda a conversao.
 */
ds18b20_status_t DS18B20_IsConversionComplete(ds18b20_t *sensor,
                                               bool *complete);

/**
 * @brief Le os nove bytes do scratchpad e valida seu CRC.
 *
 * @param[in,out] sensor Instancia inicializada.
 * @param[out] scratchpad Buffer com pelo menos DS18B20_SCRATCHPAD_SIZE bytes.
 * @return DS18B20_OK ou um codigo de erro, incluindo DS18B20_CRC_ERROR.
 * @note O buffer de saida somente e alterado depois de um CRC valido.
 * @warning Nao pode ser chamada enquanto a conversao estiver em andamento.
 */
ds18b20_status_t DS18B20_ReadScratchpad(
    ds18b20_t *sensor,
    uint8_t scratchpad[DS18B20_SCRATCHPAD_SIZE]);

/**
 * @brief Le a ultima conversao valida no formato bruto do sensor.
 *
 * @param[in,out] sensor Instancia inicializada.
 * @param[out] raw_temperature Valor assinado em unidades de 1/16 grau Celsius.
 * @return DS18B20_OK ou um codigo de erro.
 * @note Bits indefinidos das resolucoes 9, 10 e 11 bits sao zerados.
 */
ds18b20_status_t DS18B20_ReadRawTemperature(ds18b20_t *sensor,
                                             int16_t *raw_temperature);

/**
 * @brief Le a ultima conversao valida em graus Celsius.
 *
 * @param[in,out] sensor Instancia inicializada.
 * @param[out] temperature_c Temperatura em graus Celsius.
 * @return DS18B20_OK ou um codigo de erro.
 * @note Esta funcao nao inicia uma nova conversao e nao bloqueia por centenas
 *       de milissegundos.
 */
ds18b20_status_t DS18B20_ReadTemperature(ds18b20_t *sensor,
                                          float *temperature_c);

/**
 * @brief Executa uma medicao completa de forma bloqueante e com timeout.
 *
 * @param[in,out] sensor Instancia inicializada.
 * @param[out] temperature_c Temperatura em graus Celsius.
 * @return DS18B20_OK ou um codigo de erro, incluindo DS18B20_TIMEOUT.
 * @note O timeout e derivado da resolucao configurada.
 * @warning Durante a espera, o PIC continua atendendo interrupcoes, mas esta
 *          funcao bloqueia o fluxo principal.
 */
ds18b20_status_t DS18B20_ReadTemperatureBlocking(ds18b20_t *sensor,
                                                  float *temperature_c);

/**
 * @brief Altera a resolucao no scratchpad do DS18B20.
 *
 * @param[in,out] sensor Instancia inicializada.
 * @param[in] resolution Nova resolucao.
 * @return DS18B20_OK ou um codigo de erro.
 * @note TH e TL sao preservados. A configuracao nao e copiada automaticamente
 *       para EEPROM, evitando desgaste por escritas repetidas.
 */
ds18b20_status_t DS18B20_SetResolution(ds18b20_t *sensor,
                                        ds18b20_resolution_t resolution);

/**
 * @brief Calcula o CRC-8 Maxim/Dallas de um bloco de dados.
 *
 * @param[in] data Dados processados em ordem LSB first.
 * @param[in] length Quantidade de bytes.
 * @param[out] calculated_crc CRC calculado.
 * @return DS18B20_OK ou erro de parametro/ponteiro.
 */
ds18b20_status_t DS18B20_CalculateCRC(const uint8_t *data,
                                       uint8_t length,
                                       uint8_t *calculated_crc);

/**
 * @brief Compara o CRC calculado com um CRC recebido.
 *
 * @param[in] data Dados protegidos pelo CRC.
 * @param[in] length Quantidade de bytes protegidos.
 * @param[in] expected_crc CRC recebido do dispositivo.
 * @param[out] valid Recebe true quando os CRCs coincidirem.
 * @return DS18B20_OK ou erro de parametro/ponteiro.
 */
ds18b20_status_t DS18B20_VerifyCRC(const uint8_t *data,
                                    uint8_t length,
                                    uint8_t expected_crc,
                                    bool *valid);

#ifdef __cplusplus
}
#endif

#endif /* DS18B20_H */
