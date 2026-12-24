#ifndef BRIGHTNESS_SCALE_H
#define BRIGHTNESS_SCALE_H

/**
 * BrightnessScale
 *
 * Shared header-only helpers for normalizing and applying the global display
 * brightness scale factor across NeoPixel strips and MAX7219 7-segment drivers.
 *
 * Responsibilities:
 * - Clamp raw brightness scale factors into [0.0f, 1.0f].
 * - Scale 8-bit NeoPixel brightness values while keeping positive scaled outputs >= 1.
 * - Scale integer intensity values (e.g., MAX7219 0-15) with rounding and range clamping.
 */

#include <cmath>
#include <cstdint>

#define BRIGHTNESS_SCALE_MIN 0.0f
#define BRIGHTNESS_SCALE_MAX 1.0f
#define BRIGHTNESS_BYTE_MIN_NONZERO 1
#define BRIGHTNESS_BYTE_MAX 255
#define INTENSITY_MIN 0

inline float clampBrightnessScale(float scale) {
    if (scale < BRIGHTNESS_SCALE_MIN) return BRIGHTNESS_SCALE_MIN;
    if (scale > BRIGHTNESS_SCALE_MAX) return BRIGHTNESS_SCALE_MAX;
    return scale;
}

inline uint8_t scaleBrightnessByte(uint8_t baseBrightness, float scale) {
    float clampedScale = clampBrightnessScale(scale);
    if (baseBrightness == 0 || clampedScale <= BRIGHTNESS_SCALE_MIN) {
        return 0;
    }
    int scaled = static_cast<int>(roundf(baseBrightness * clampedScale));
    if (scaled < BRIGHTNESS_BYTE_MIN_NONZERO) return BRIGHTNESS_BYTE_MIN_NONZERO;
    if (scaled > BRIGHTNESS_BYTE_MAX) return BRIGHTNESS_BYTE_MAX;
    return static_cast<uint8_t>(scaled);
}

inline int scaleIntensity(int baseIntensity, float scale, int maxVal) {
    float clampedScale = clampBrightnessScale(scale);
    int scaled = static_cast<int>(roundf(baseIntensity * clampedScale));
    if (scaled < INTENSITY_MIN) return INTENSITY_MIN;
    if (scaled > maxVal) return maxVal;
    return scaled;
}

#endif // BRIGHTNESS_SCALE_H
