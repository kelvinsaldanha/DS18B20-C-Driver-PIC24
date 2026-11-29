/**
 * @file main.c
 * @brief Example: PIC24FJ256GB106 + DS18B20 (MPLAB X + XC16).
 *
 * Demonstrates:
 *   - Driver initialization (ROM read, CRC, power check).
 *   - Blocking temperature read with timeout.
 *   - Main loop sampling the temperature once per second.
 *
 * Requires:
 *   - user.h with FCY and IPL macros (provided in this directory).
 *   - DQ pin configured in ds18b20.h (default: RD5 on PIC24FJ256GB106).
 */

#include "user.h"
#include "ds18b20.h"

int main(void)
{
    ds18b20_t sensor;
    ds18b20_status_t status;
    float temperature_c;

    /* Initialize the driver: set up GPIO, read the ROM code, validate CRC,
     * verify external power, and obtain the current resolution. */
    status = DS18B20_Init(&sensor);
    if (status != DS18B20_OK)
    {
        /* Initialization failed. Place a breakpoint here and inspect
         * 'status' in the MPLAB X debugger to identify the cause. */
        while (1)
        {
            /* halt */
        }
    }

    /* Optional: change resolution to 12 bits (0.0625 C).
     * The factory default is already 12 bits. */
    /* (void)DS18B20_SetResolution(&sensor, DS18B20_RESOLUTION_12_BIT); */

    while (1)
    {
        status = DS18B20_ReadTemperatureBlocking(&sensor, &temperature_c);

        if (status == DS18B20_OK)
        {
            /* Here 'temperature_c' holds the temperature in degrees Celsius.
             * Send it over UART, store it, display it on an LCD, etc.
             *
             * For debugging: place a breakpoint on this line and inspect
             * 'temperature_c' in the MPLAB X Variables window. */
            (void)temperature_c;
        }
        else
        {
            /* Transient error (I/O, timeout, CRC). Retry on the next cycle. */
        }

        __delay_ms(1000);
    }

    return 0;
}
