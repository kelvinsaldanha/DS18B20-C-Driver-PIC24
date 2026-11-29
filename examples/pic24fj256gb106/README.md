# PIC24FJ256GB106 Example — DS18B20

This example shows how to use the `ds18b20` driver on the
**PIC24FJ256GB106** with **MPLAB X IDE** and **XC16**.

## Wiring

| PIC24FJ256GB106 | DS18B20 |
|---|---|
| RD5 (DQ, open-drain) | DQ |
| 3V3 | VDD |
| GND | GND |
| 4.7 kΩ between DQ and 3V3 | pull-up |

> The driver **does not support parasitic power**. The sensor's VDD pin
> **must** be connected to 3.3 V.

## Files in this directory

| File | Purpose |
|---|---|
| `user.h` | Defines `FCY` (core frequency) and the `SET_AND_SAVE_CPU_IPL` / `RESTORE_CPU_IPL` macros |
| `main.c` | Usage example: initializes the driver and reads the temperature in a loop |

## What you must adjust

1. **`FCY` in `user.h`** — must match the actual `Fcy` of your MPLAB X project.
   The default assumes an 8 MHz crystal × PLL 4 → 32 MHz Fosc → 16 MHz Fcy.

2. **DQ pin** — is defined in `include/ds18b20.h` (default: `RD5` on
   PIC24FJ256GB106, with `ODC` for open-drain). To use another pin,
   redefine the `DS18B20_DQ_TRIS`, `DS18B20_DQ_LAT`, `DS18B20_DQ_PORT`
   and `DS18B20_DQ_ODC` macros **before** including `ds18b20.h`.

3. **Configuration Bits** — set them in MPLAB X for your hardware
   (oscillator, watchdog, etc.).

## How to integrate into MPLAB X

1. Create a new project for the PIC24FJ256GB106 (XC16).
2. Add `src/ds18b20.c` to the project.
3. Add `examples/pic24fj256gb106/main.c` and `user.h` to the project
   (or copy `user.h` to the project's root folder).
4. In **Project Properties → XC16 → Compiler → Include directories**, add:
   - `include/`
   - `examples/pic24fj256gb106/` (so `user.h` can be found)
5. Build and download.

## Debugging tips

- If `DS18B20_Init()` returns `DS18B20_DEVICE_NOT_FOUND`, check the
  4.7 kΩ pull-up between DQ and 3V3 and the physical connection.
- If it returns `DS18B20_UNSUPPORTED_POWER_MODE`, the sensor is in
  parasitic mode — connect VDD.
- If it returns `DS18B20_CRC_ERROR`, check for bus noise and cable length.
- If it returns `DS18B20_BUS_ERROR`, check whether the DQ pin is stuck LOW
  (short, missing pull-up, or wrong pin).
