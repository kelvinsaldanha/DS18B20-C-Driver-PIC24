# DS18B20 C Driver — PIC24FJ256GB106

<div align="center">

![C](https://img.shields.io/badge/language-C-blue?style=for-the-badge&logo=c)
![Platform](https://img.shields.io/badge/platform-PIC24FJ256GB106-lightgrey?style=for-the-badge)
![Protocol](https://img.shields.io/badge/protocol-1--Wire-yellow?style=for-the-badge)
![License](https://img.shields.io/badge/license-MIT-green?style=for-the-badge)
![Status](https://img.shields.io/badge/status-stable-brightgreen?style=for-the-badge)
![Institution](https://img.shields.io/badge/CEFET--MG%20%7C%20UFCI-Final%20Project-orange?style=for-the-badge)

**A bare-metal C driver for the DS18B20 digital temperature sensor over 1-Wire GPIO, developed as a final project for the third year of the Integrated Technical High School in Biomedical Equipment at CEFET-MG (now UFCI).**

[Overview](#-overview) · [Features](#-features) · [Quick Start](#-quick-start) · [Full API](#-full-api) · [Function Catalog](#-function-catalog) · [References](#-references)

</div>

---

## 📋 Table of Contents

- [Overview](#-overview)
- [Academic Context](#-academic-context)
- [Features](#-features)
- [Project Structure](#-project-structure)
- [Requirements](#-requirements)
- [Pin Configuration](#-pin-configuration)
- [Quick Start](#-quick-start)
  - [1. Configure the DQ pin](#1-configure-the-dq-pin)
  - [2. Initialize the sensor](#2-initialize-the-sensor)
  - [3. Non-blocking acquisition](#3-non-blocking-acquisition)
  - [4. Blocking acquisition](#4-blocking-acquisition)
- [Full API](#-full-api)
  - [Types and Structures](#types-and-structures)
  - [Initialization and Bus Control](#initialization-and-bus-control)
  - [Temperature Acquisition](#temperature-acquisition)
  - [Scratchpad and Resolution](#scratchpad-and-resolution)
  - [CRC Utilities](#crc-utilities)
- [Function Catalog](#-function-catalog)
- [1-Wire Timing](#-1-wire-timing)
- [Important Notes](#-important-notes)
- [References](#-references)
- [Authors and Acknowledgements](#-authors-and-acknowledgements)
- [License](#-license)

---

## 🔍 Overview

The **DS18B20 C Driver** is a bare-metal C library for communicating with the **DS18B20** digital thermometer from Maxim Integrated using the **1-Wire protocol implemented entirely via GPIO bit-banging**. It was designed for the **PIC24FJ256GB106** microcontroller compiled via **MPLAB X / XC16**, with no external library dependencies beyond the standard C runtime.

The driver supports both **blocking** and **non-blocking** temperature conversion, full **CRC-8 (Dallas/Maxim)** validation of the ROM code and scratchpad, configurable **9 to 12-bit resolution**, and explicit error reporting for every failure mode.

> **⚠️ Important:** This version supports a **single DS18B20** sensor in **externally powered mode** (VDD pin connected to 3.3 V). Parasite power and strong pull-up modes are **not supported**.

---

## 🎓 Academic Context

This project was developed by **Kelvin Saldanha Mateus and Kauan Kerlon Costa de Jesus** as the **final project of the third year** of the Integrated Technical High School in Biomedical Equipment at **CEFET-MG (now UFCI — Federal University of Sciences and Innovation)**, located in Belo Horizonte, Minas Gerais, Brazil.

The project integrates practical knowledge from biomedical instrumentation, embedded systems, low-level digital communication, and clinical engineering concepts acquired throughout the course. It demonstrates how precise, reliable temperature sensing — a cornerstone of biomedical device design — can be implemented from scratch on a microcontroller without any middleware or OS abstraction.

**ChatGPT** (OpenAI) was used as a support tool during the development process — assisting with logic review, timing validation, technical documentation, and consistency checks against the DS18B20 datasheet.

---

## ✅ Features

| Category | Details |
|----------|---------|
| **Protocol** | 1-Wire implemented entirely via GPIO bit-banging |
| **Conversion modes** | Blocking (with timeout) and non-blocking (polling) |
| **Resolution** | 9, 10, 11, or 12 bits (configurable at runtime) |
| **Temperature output** | Raw 16-bit signed integer or `float` in degrees Celsius |
| **CRC validation** | CRC-8 Dallas/Maxim on ROM code and scratchpad |
| **ROM code** | Family code, 6-byte serial number, and CRC parsed and stored |
| **Power mode check** | Confirms external VDD supply; rejects parasite-powered devices |
| **Error reporting** | 13 explicit status codes covering every failure scenario |
| **Presence detection** | Standalone `IsPresent()` without raising a hard error |
| **Scratchpad access** | Full 9-byte read with CRC verification |
| **Non-destructive reads** | TH/TL alarm registers preserved during resolution changes |
| **Platform** | PIC24FJ256GB106 / MPLAB XC16, C99, no external dependencies |

---

## 📁 Project Structure

```
kelvinsaldanha-ds18b20-c-driver-pic24/
├── README.md                        ← This file
├── LICENSE                          ← MIT License
├── include/
│   └── ds18b20.h                    ← Public declarations, types, and API
├── src/
│   └── ds18b20.c                    ← Full driver implementation
└── examples/
    └── pic24fj256gb106/
        ├── README.md                ← Platform-specific instructions
        ├── main.c                   ← Working example for the PIC24FJ256GB106
        └── user.h                   ← FCY and project configuration
```

---

## 🔧 Requirements

### Hardware
- **Sensor:** DS18B20 (Maxim Integrated / Analog Devices)
- **Microcontroller:** PIC24FJ256GB106 (or any PIC24 with a suitable GPIO)
- **Power supply:** 3.3 V at VDD and GND (external power mode — **not parasite**)
- **Pull-up resistor:** 4.7 kΩ between DQ and 3.3 V
- **DQ pin:** Configured as open-drain output (ODC bit set)

### Software
- **Compiler:** MPLAB XC16 (C99)
- **IDE:** MPLAB X (recommended)
- **Required definition:** `FCY` must be defined before including `libpic30.h` (see `user.h`)
- **C standard:** C99 (`<stdbool.h>`, `<stdint.h>`, `<stddef.h>`)
- **No external library dependencies**

### Electrical connection

```
         3.3 V
           │
          4.7 kΩ
           │
PIC24 RD5 ─┼──────── DS18B20 DQ
(open-drain)         │
                    DS18B20
                     VDD ── 3.3 V
                     GND ── GND
```

---

## 🔌 Pin Configuration

The DQ pin is configured via macros in `ds18b20.h`. The defaults map to **RD5** of the PIC24FJ256GB106 in open-drain mode:

```c
#define DS18B20_PIN_CONFIGURED  1U

#define DS18B20_DQ_TRIS   TRISDbits.TRISD5
#define DS18B20_DQ_LAT    LATDbits.LATD5
#define DS18B20_DQ_PORT   PORTDbits.RD5
#define DS18B20_DQ_ODC    ODCDbits.ODD5
```

To use a different pin, override these macros **before** including `ds18b20.h`:

```c
#define DS18B20_PIN_CONFIGURED  1U
#define DS18B20_DQ_TRIS   TRISBbits.TRISB7
#define DS18B20_DQ_LAT    LATBbits.LATB7
#define DS18B20_DQ_PORT   PORTBbits.RB7
#define DS18B20_DQ_ODC    ODCBbits.ODCB7

#include "ds18b20.h"
```

If the DQ pin is analog-capable, also define `DS18B20_DQ_CONFIG_DIGITAL()` to switch it to digital mode:

```c
#define DS18B20_DQ_CONFIG_DIGITAL() do { ANSBbits.ANSB7 = 0; } while (0)
```

---

## 🚀 Quick Start

### 1. Configure the DQ pin

Ensure `FCY` is defined in `user.h` and the DQ pin macros match your hardware before including the driver.

### 2. Initialize the sensor

```c
#include "ds18b20.h"

ds18b20_t tempSensor;

ds18b20_status_t status = DS18B20_Init(&tempSensor);

if (status != DS18B20_OK) {
    // Handle: device not found, CRC error, parasite power detected, etc.
}
```

`DS18B20_Init()` performs the full startup sequence: GPIO configuration, 1-Wire reset, ROM code read with CRC validation, power mode confirmation, and resolution detection from the scratchpad.

### 3. Non-blocking acquisition

Use this pattern when the main loop must remain responsive during the conversion window (up to 750 ms at 12-bit resolution):

```c
bool ready = false;

// Start conversion — returns immediately
status = DS18B20_StartConversion(&tempSensor);
if (status != DS18B20_OK) { /* handle error */ }

// Poll until conversion is done
do {
    status = DS18B20_IsConversionComplete(&tempSensor, &ready);
    if (status != DS18B20_OK) { /* handle error */ }
    // Other tasks can run here
} while (!ready);

// Read the result
float temperature = 0.0f;
status = DS18B20_ReadTemperature(&tempSensor, &temperature);
if (status == DS18B20_OK) {
    // Use temperature (°C)
}
```

### 4. Blocking acquisition

Use when simplicity matters more than responsiveness:

```c
float temperature = 0.0f;

status = DS18B20_ReadTemperatureBlocking(&tempSensor, &temperature);

if (status == DS18B20_OK) {
    // Use temperature (°C)
} else if (status == DS18B20_TIMEOUT) {
    // Sensor did not complete conversion within the expected window
}
```

---

## 📚 Full API

### Types and Structures

#### `ds18b20_status_t` — Return code

Every function returns one of these values:

| Code | Meaning |
|------|---------|
| `DS18B20_OK` | Operation successful |
| `DS18B20_ERROR` | Unexpected internal failure |
| `DS18B20_INVALID_PARAMETER` | Invalid argument passed |
| `DS18B20_TIMEOUT` | Operation exceeded the allowed time window |
| `DS18B20_DEVICE_NOT_FOUND` | No device responded on the 1-Wire bus |
| `DS18B20_CRC_ERROR` | CRC mismatch in ROM code or scratchpad |
| `DS18B20_BUS_ERROR` | Bus stuck low or unrecoverable electrical condition |
| `DS18B20_NOT_INITIALIZED` | `DS18B20_Init()` has not been called |
| `DS18B20_NULL_POINTER` | Null pointer argument |
| `DS18B20_BUSY` | A conversion is already in progress |
| `DS18B20_NOT_READY` | Conversion has not completed yet |
| `DS18B20_UNSUPPORTED_DEVICE` | Family code does not match `0x28` |
| `DS18B20_UNSUPPORTED_POWER_MODE` | Parasite-powered device detected |

---

#### `ds18b20_resolution_t` — ADC resolution

| Enum | Resolution | Conversion time (max) | LSB size |
|------|-----------|----------------------|---------|
| `DS18B20_RESOLUTION_9_BIT` | 9 bits | ~93.75 ms | 0.5 °C |
| `DS18B20_RESOLUTION_10_BIT` | 10 bits | ~187.5 ms | 0.25 °C |
| `DS18B20_RESOLUTION_11_BIT` | 11 bits | ~375 ms | 0.125 °C |
| `DS18B20_RESOLUTION_12_BIT` | 12 bits | ~750 ms | 0.0625 °C |

The numeric value of each enum member maps directly to the R1:R0 bits of the DS18B20 configuration register.

---

#### `ds18b20_rom_t` — 64-bit ROM code

```c
typedef struct {
    uint8_t family_code;                        // Always 0x28 for DS18B20
    uint8_t serial_number[DS18B20_SERIAL_NUMBER_SIZE]; // 6-byte unique ID
    uint8_t crc;                                // CRC-8 of the first 7 bytes
} ds18b20_rom_t;
```

---

#### `ds18b20_t` — Driver instance

```c
typedef struct {
    ds18b20_rom_t        rom;                   // Parsed ROM code
    ds18b20_resolution_t resolution;            // Current ADC resolution
    bool                 initialized;           // Set by DS18B20_Init()
    bool                 conversion_in_progress;// Set by StartConversion()
    bool                 conversion_valid;      // Set after a successful read
} ds18b20_t;
```

Fields are public for inspection during debugging. Modify them only through the `DS18B20_` API functions.

---

### Initialization and Bus Control

#### `DS18B20_Init()`
```c
ds18b20_status_t DS18B20_Init(ds18b20_t *sensor);
```
Main entry point. Configures the DQ GPIO as open-drain, issues a 1-Wire reset, reads and validates the 64-bit ROM code (CRC-8 and family code `0x28`), confirms external power supply, and reads the current resolution from the scratchpad.

> **Note:** The DS18B20 power-on temperature of +85 °C is recognized and **not marked** as a valid conversion result.

---

#### `DS18B20_Reset()`
```c
ds18b20_status_t DS18B20_Reset(ds18b20_t *sensor);
```
Issues the 1-Wire reset sequence and checks for a valid presence pulse. Any ongoing conversion or previous result is invalidated. Returns `DS18B20_DEVICE_NOT_FOUND` if no presence pulse is detected, or `DS18B20_BUS_ERROR` if the bus is stuck low.

---

#### `DS18B20_IsPresent()`
```c
ds18b20_status_t DS18B20_IsPresent(ds18b20_t *sensor, bool *present);
```
Checks whether a device responds to the 1-Wire reset without treating its absence as a hard error. `present` is set to `true` when a valid presence pulse is received, or `false` when no device is found. Returns `DS18B20_BUS_ERROR` only for electrical failures (bus stuck low). Invalidates any previous conversion state.

---

### Temperature Acquisition

#### `DS18B20_StartConversion()`
```c
ds18b20_status_t DS18B20_StartConversion(ds18b20_t *sensor);
```
Issues the `CONVERT T` command (`0x44`) without blocking. The conversion runs on the sensor's internal ADC while the MCU is free to perform other tasks. Call `DS18B20_IsConversionComplete()` to poll for completion before reading.

---

#### `DS18B20_IsConversionComplete()`
```c
ds18b20_status_t DS18B20_IsConversionComplete(ds18b20_t *sensor,
                                               bool *complete);
```
Reads a single bit from the 1-Wire bus to check whether the ongoing conversion has finished. This function **does not block** — it performs exactly one read slot and returns immediately. `complete` is set to `true` when the sensor signals readiness.

---

#### `DS18B20_ReadTemperature()`
```c
ds18b20_status_t DS18B20_ReadTemperature(ds18b20_t *sensor,
                                          float *temperature_c);
```
Reads the last validated conversion result and returns it in degrees Celsius as a `float`. **Does not start a new conversion and does not block.** Returns `DS18B20_NOT_READY` if no valid conversion is available yet.

---

#### `DS18B20_ReadRawTemperature()`
```c
ds18b20_status_t DS18B20_ReadRawTemperature(ds18b20_t *sensor,
                                             int16_t *raw_temperature);
```
Returns the last validated conversion in the sensor's native signed 16-bit format, where each LSB represents 1/16 °C. Undefined bits for resolutions below 12 bits are **masked to zero** before the value is returned.

Conversion formula:
```c
float celsius = (float)raw_temperature / 16.0f;
```

---

#### `DS18B20_ReadTemperatureBlocking()`
```c
ds18b20_status_t DS18B20_ReadTemperatureBlocking(ds18b20_t *sensor,
                                                  float *temperature_c);
```
Convenience function that combines `StartConversion()`, polling, and `ReadTemperature()` in one call. Blocks the main flow for the duration of the conversion (up to ~750 ms at 12-bit resolution). The timeout is derived automatically from the configured resolution. Interrupts continue to be serviced during the wait.

---

### Scratchpad and Resolution

#### `DS18B20_ReadScratchpad()`
```c
ds18b20_status_t DS18B20_ReadScratchpad(ds18b20_t *sensor,
                                         uint8_t scratchpad[DS18B20_SCRATCHPAD_SIZE]);
```
Reads all nine bytes of the DS18B20 scratchpad and validates the CRC-8 of the entire block. The output buffer is **only written after a valid CRC**. Cannot be called while a conversion is in progress.

Scratchpad byte layout:

| Index | Content |
|-------|---------|
| 0 | Temperature LSB |
| 1 | Temperature MSB |
| 2 | TH alarm register |
| 3 | TL alarm register |
| 4 | Configuration register (resolution bits R1:R0) |
| 5–7 | Reserved (factory values) |
| 8 | CRC-8 |

---

#### `DS18B20_SetResolution()`
```c
ds18b20_status_t DS18B20_SetResolution(ds18b20_t *sensor,
                                        ds18b20_resolution_t resolution);
```
Reads the current scratchpad, updates only the configuration register (bits R1:R0), and writes the modified scratchpad back to the sensor. **TH and TL alarm registers are preserved.** The new configuration is intentionally **not copied to EEPROM** to prevent unnecessary write cycles. The driver's cached resolution is updated immediately on success.

---

### CRC Utilities

#### `DS18B20_CalculateCRC()`
```c
ds18b20_status_t DS18B20_CalculateCRC(const uint8_t *data,
                                       uint8_t length,
                                       uint8_t *calculated_crc);
```
Computes the **CRC-8 Dallas/Maxim** (reflected polynomial `0x8C`) over `length` bytes of `data`, LSB-first. The result is written to `calculated_crc`. Useful for validating custom data blocks independently of the driver's internal verification.

---

#### `DS18B20_VerifyCRC()`
```c
ds18b20_status_t DS18B20_VerifyCRC(const uint8_t *data,
                                    uint8_t length,
                                    uint8_t expected_crc,
                                    bool *valid);
```
Computes the CRC-8 over `data` and compares it against `expected_crc`. Sets `valid` to `true` on a match. Returns `DS18B20_OK` regardless of whether the CRC matched — the match result is communicated through `valid`, not the return code.

---

## 📋 Function Catalog

| Function | Typical call | Purpose |
|----------|-------------|---------|
| `DS18B20_Init()` | `DS18B20_Init(&tempSensor)` | Configures GPIO, finds the sensor, validates ROM, CRC, and power supply |
| `DS18B20_Reset()` | `DS18B20_Reset(&tempSensor)` | Issues a 1-Wire reset and checks for a presence pulse |
| `DS18B20_IsPresent()` | `DS18B20_IsPresent(&tempSensor, &present)` | Checks whether a DS18B20 is connected, without raising a hard error |
| `DS18B20_StartConversion()` | `DS18B20_StartConversion(&tempSensor)` | Starts a temperature conversion without blocking |
| `DS18B20_IsConversionComplete()` | `DS18B20_IsConversionComplete(&tempSensor, &ready)` | Polls a single bit to check whether the conversion has finished |
| `DS18B20_ReadScratchpad()` | `DS18B20_ReadScratchpad(&tempSensor, buffer)` | Reads all 9 scratchpad bytes and verifies the CRC |
| `DS18B20_ReadRawTemperature()` | `DS18B20_ReadRawTemperature(&tempSensor, &raw)` | Returns the last valid result as a signed 16-bit raw value |
| `DS18B20_ReadTemperature()` | `DS18B20_ReadTemperature(&tempSensor, &temp)` | Returns the last valid result in degrees Celsius |
| `DS18B20_ReadTemperatureBlocking()` | `DS18B20_ReadTemperatureBlocking(&tempSensor, &temp)` | Starts conversion, waits for completion, and returns the temperature |
| `DS18B20_SetResolution()` | `DS18B20_SetResolution(&tempSensor, DS18B20_RESOLUTION_10_BIT)` | Changes the ADC resolution (9, 10, 11, or 12 bits); preserves TH/TL |
| `DS18B20_CalculateCRC()` | `DS18B20_CalculateCRC(buffer, n, &crc)` | Computes Dallas/Maxim CRC-8 over a data block |
| `DS18B20_VerifyCRC()` | `DS18B20_VerifyCRC(buffer, n, crc, &valid)` | Compares a computed CRC against a received CRC |

---

## ⏱️ 1-Wire Timing

The driver implements the 1-Wire protocol timing according to the DS18B20 datasheet. All delays are generated via `__delay_us()` from `libpic30.h` and depend on a correctly defined `FCY`.

| Operation | Key timing |
|-----------|-----------|
| Reset pulse (DQ low) | 500 µs |
| Presence sample window | 65 µs after releasing DQ |
| Reset high remainder | 420 µs |
| Write-0 slot (DQ low) | 65 µs |
| Write-1 slot (DQ low) | 5 µs + 55 µs high |
| Read init (DQ low) | 3 µs |
| Read sample point | 9 µs after init |
| Read slot remainder | 48 µs |
| Recovery between slots | 5 µs |

> **Critical:** `FCY` must reflect the actual CPU clock frequency. Incorrect `FCY` values directly cause 1-Wire timing violations and unreliable communication.

---

## ⚠️ Important Notes

### Single-device limitation
This driver uses `READ ROM` (`0x33`) instead of `MATCH ROM` (`0x55`), which means it only works correctly when **exactly one DS18B20** is on the bus. Multiple devices will cause ROM code collision and undefined behavior.

### Parasite power
Parasite power mode (DQ pin powering the sensor) is **explicitly rejected** at initialization. The driver reads the power supply mode register and returns `DS18B20_UNSUPPORTED_POWER_MODE` if a parasite-powered device is detected.

### Power-on temperature (+85 °C)
The DS18B20 ships with a default scratchpad temperature of **+85 °C**. The driver detects this condition and does not mark it as a valid conversion result, preventing false readings immediately after power-up.

### EEPROM write cycles
`DS18B20_SetResolution()` deliberately does **not** issue the `COPY SCRATCHPAD` command. This avoids unnecessary EEPROM write cycles if resolution is changed frequently at runtime. If persistence across power cycles is required, the application must issue the command directly using `DS18B20_WriteRegister()`.

### CRC-8 polynomial
The driver uses the **reflected Dallas/Maxim CRC-8 polynomial `0x8C`**, which is the bit-reversed form of the standard `0x31` polynomial. This matches the hardware CRC engine used by all Maxim/Dallas 1-Wire devices.

### Interrupt safety
The 1-Wire protocol is timing-critical. Interrupts with latencies larger than the minimum slot widths (~3–5 µs) **may corrupt communication**. Consider disabling high-priority interrupts around 1-Wire transactions if timing jitter is a concern on your hardware.

---

## 📖 References

| Resource | Link |
|----------|------|
| DS18B20 Datasheet — Maxim Integrated | [Analog Devices / Maxim](https://www.analog.com/en/products/ds18b20.html) |
| PIC24FJ256GB106 Datasheet — Microchip | [Microchip Technology](https://www.microchip.com/en-us/product/PIC24FJ256GB106) |
| MPLAB XC16 Compiler | [Microchip MPLAB XC16](https://www.microchip.com/en-us/tools-resources/develop/mplab-xc-compilers) |
| 1-Wire Protocol — Application Note 126 | [Maxim AN-126](https://www.analog.com/en/resources/app-notes/1wire-communication-through-software.html) |
| This project's repository | [github.com/kelvinsaldanha/DS18B20-C-Driver-PIC24](https://github.com/kelvinsaldanha/kelvinsaldanha-ds18b20-c-driver-pic24) |

---

## 👥 Authors and Acknowledgements

**Developed by:**

| Name | Role |
|------|------|
| **Kelvin Saldanha Mateus** | Developer |
| **Kauan Kerlon Costa de Jesus** | Developer |

Third-year students of the Integrated Technical High School in Biomedical Equipment
**CEFET-MG (now UFCI — Federal University of Sciences and Innovation)**
Belo Horizonte, Minas Gerais, Brazil

---

**Academic supervision:**

| Name | Title and Role |
|------|---------------|
| **Alexandre Farias, D.Sc.** | Project Advisor — Biomedical Instrumentation, CEFET-MG |
| **Tálita Sono, D.Sc.** | Co-advisor — Embedded Systems, CEFET-MG |

---

**External tools and references:**

- Development assisted by **ChatGPT** (OpenAI) — used as a support tool for logic review, 1-Wire timing validation, technical documentation, and consistency checks against the DS18B20 datasheet

---

## 📄 License

This project is licensed under the **MIT License** — see the [LICENSE](LICENSE) file for full details.

```
MIT License

Copyright (c) 2024 Kelvin Saldanha Mateus, Kauan Kerlon Costa de Jesus

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

---

<div align="center">

**Made with 💙 by CEFET-MG (UFCI) students**
*"From the classroom to the repository — biomedical instrumentation in practice."*

</div>
