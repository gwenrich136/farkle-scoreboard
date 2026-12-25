#ifndef GameConstants_h
#define GameConstants_h

#include <cstdint>

#define MAX_PLAYERS 8
#define HUE_MAX_16BIT 65536

// Starting Color Picker (2-stage hue wheel) geometry & step constants
#define TEXT_DISPLAY_WHITE_SENTINEL 0xFFFF
#define COLOR_WHEEL_COARSE_STEPS 32
#define COLOR_WHEEL_COARSE_HUE_STEP 2048
#define COLOR_WHEEL_FINE_STEPS 16
#define COLOR_WHEEL_FINE_MIDPOINT 8
#define COLOR_WHEEL_FINE_HUE_STEP 256

inline uint16_t sanitizePlayerHue(uint16_t hue) {
    return (hue == TEXT_DISPLAY_WHITE_SENTINEL) ? 0 : hue;
}

inline uint16_t colorWheelCoarseHue(uint16_t baseHue, int idx) {
    return static_cast<uint16_t>(
        (static_cast<uint32_t>(baseHue) + static_cast<uint32_t>(idx) * COLOR_WHEEL_COARSE_HUE_STEP) % HUE_MAX_16BIT);
}

inline uint16_t colorWheelFineHue(uint16_t centerHue, int idx) {
    int32_t offset = static_cast<int32_t>(idx - COLOR_WHEEL_FINE_MIDPOINT) * COLOR_WHEEL_FINE_HUE_STEP;
    return static_cast<uint16_t>((static_cast<int32_t>(centerHue) + offset + HUE_MAX_16BIT) % HUE_MAX_16BIT);
}

#endif
