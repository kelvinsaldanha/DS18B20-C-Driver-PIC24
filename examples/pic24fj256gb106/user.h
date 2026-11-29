/**
 * @file user.h
 * @brief Global project configuration (PIC24FJ256GB106 example).
 *
 * This file must be included BEFORE libpic30.h, because it defines FCY.
 * It also provides the SET_AND_SAVE_CPU_IPL / RESTORE_CPU_IPL macros used
 * by the ds18b20 driver to protect timing-critical sections.
 */

#ifndef USER_H
#define USER_H

#include <xc.h>

/* ============================================================
 * Operating frequency
 * ------------------------------------------------------------
 * Adjust FCY to match the real configuration of your MPLAB X project.
 *
 * Example: 8 MHz crystal * PLL 4 = 32 MHz Fosc -> Fcy = 16 MHz.
 * If you change the clock in Configuration Bits, update FCY here.
 * ============================================================ */
#define FCY 16000000UL  /* 16 MHz */

/* libpic30.h requires FCY to be already defined. */
#include <libpic30.h>

/* ============================================================
 * Save and restore the interrupt priority level
 * ============================================================ */
#define SET_AND_SAVE_CPU_IPL(saved_ipl, new_ipl) \
    do {                                         \
        (saved_ipl) = SR;                        \
        SRbits.IPL = (new_ipl);                  \
    } while (0)

#define RESTORE_CPU_IPL(saved_ipl) \
    do {                           \
        SR = (saved_ipl);          \
    } while (0)

#endif /* USER_H */
