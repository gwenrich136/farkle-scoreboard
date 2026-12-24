#ifndef NEO_PIXEL_SHOW_H
#define NEO_PIXEL_SHOW_H

/**
 * @file NeoPixelShow.h
 * @brief Deterministic 800 kHz WS2812B/XL-5050RGBC-2812B transmitter for Renesas RA4M1 (Uno R4 WiFi).
 *
 * Responsibilities:
 * - Transmit the GRB pixel buffer managed by Adafruit_NeoPixel with dead-center pulse timings
 *   (T0H ~300 ns, T1H ~700 ns, period 1250 ns @ 48 MHz) to avoid Bit-0 (G7) corruption on
 *   XL-5050RGBC-2812B LEDs where Adafruit_NeoPixel's Renesas T0H exceeds ~410 ns (Issue #178).
 * - Guarantee a clean LOW reset window (>350 us) before Bit 0 and keep interrupts disabled across
 *   the entire frame.
 * - Fall back to strip.show() on non-Renesas builds (including native/component unit tests).
 */

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

#if defined(ARDUINO_ARCH_RENESAS_UNO)

#define RA4M1_ARM_DEMCR               (*(volatile uint32_t *)0xE000EDFC)
#define RA4M1_ARM_DEMCR_TRCENA        (1UL << 24)
#define RA4M1_ARM_DWT_CTRL            (*(volatile uint32_t *)0xE0001000)
#define RA4M1_ARM_DWT_CTRL_CYCCNTENA  (1UL << 0)
#define RA4M1_ARM_DWT_CYCCNT          (*(volatile uint32_t *)0xE0001004)

#define RA4M1_NEO_RESET_US            350UL
#define RA4M1_NEO_PERIOD_CYCLES       60UL  // 1250 ns @ 48 MHz (800 kHz)
#define RA4M1_NEO_T0H_WAIT_CYCLES     4UL   // ~14-15 cycles total HIGH (~292-312 ns, verified via objdump)
#define RA4M1_NEO_T1H_WAIT_CYCLES     24UL  // ~34-38 cycles total HIGH (~708-792 ns, verified via objdump)
#define RA4M1_NEO_BYTES_PER_PIXEL     3U

static inline void showNeoPixels(Adafruit_NeoPixel& strip) {
    uint8_t* pixels = strip.getPixels();
    int16_t pin = strip.getPin();
    uint16_t numBytes = strip.numPixels() * RA4M1_NEO_BYTES_PER_PIXEL;
    if (!pixels || pin < 0 || numBytes == 0) {
        return;
    }

    bsp_io_port_pin_t ioPin = g_pin_cfg[pin].pin;
    R_PORT0_Type* port = R_PORT0 + ((uint32_t)(R_PORT1 - R_PORT0) * (ioPin >> 8U));
    volatile uint16_t* const setReg = &(port->POSR);
    volatile uint16_t* const clrReg = &(port->PORR);
    const uint16_t mask = (uint16_t)(1U << (ioPin & 0xFFU));

    // Guarantee data line is LOW for a full WS2812B reset period before Bit 0
    *clrReg = mask;
    delayMicroseconds(RA4M1_NEO_RESET_US);

    RA4M1_ARM_DEMCR |= RA4M1_ARM_DEMCR_TRCENA;
    RA4M1_ARM_DWT_CTRL |= RA4M1_ARM_DWT_CTRL_CYCCNTENA;

    const uint8_t* p = pixels;
    const uint8_t* const end = pixels + numBytes;

    noInterrupts();

    uint32_t bitStart = RA4M1_ARM_DWT_CYCCNT - RA4M1_NEO_PERIOD_CYCLES;
    while (p < end) {
        uint8_t byteVal = *p++;
        for (uint8_t bitMask = 0x80U; bitMask != 0U; bitMask >>= 1U) {
            while ((RA4M1_ARM_DWT_CYCCNT - bitStart) < RA4M1_NEO_PERIOD_CYCLES) {
            }
            if (byteVal & bitMask) {
                *setReg = mask;
                bitStart = RA4M1_ARM_DWT_CYCCNT;
                while ((RA4M1_ARM_DWT_CYCCNT - bitStart) < RA4M1_NEO_T1H_WAIT_CYCLES) {
                }
                *clrReg = mask;
            } else {
                *setReg = mask;
                bitStart = RA4M1_ARM_DWT_CYCCNT;
                while ((RA4M1_ARM_DWT_CYCCNT - bitStart) < RA4M1_NEO_T0H_WAIT_CYCLES) {
                }
                *clrReg = mask;
            }
        }
    }

    // Complete final bit period before releasing interrupts
    while ((RA4M1_ARM_DWT_CYCCNT - bitStart) < RA4M1_NEO_PERIOD_CYCLES) {
    }

    interrupts();
}

#else

static inline void showNeoPixels(Adafruit_NeoPixel& strip) {
    strip.show();
}

#endif // ARDUINO_ARCH_RENESAS_UNO

#endif // NEO_PIXEL_SHOW_H
