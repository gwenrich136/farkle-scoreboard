#ifndef FASTLED_H
#define FASTLED_H

#include <cstdint>
#include <map>

// Color order and LED chipset tags for FastLED::addLeds<CHIPSET, PIN, ORDER>()
enum EOrder {
    RGB = 0,
    GRB = 1
};

struct WS2812B {};

/**
 * CRGB (Native Mock)
 *
 * Lightweight 3-byte color struct mimicking FastLED's CRGB for host unit tests.
 */
struct CRGB {
    uint8_t r;
    uint8_t g;
    uint8_t b;

    CRGB() : r(0), g(0), b(0) {}
    CRGB(uint8_t r_, uint8_t g_, uint8_t b_) : r(r_), g(g_), b(b_) {}

    uint32_t pack() const {
        return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
    }

    bool operator==(const CRGB& other) const {
        return r == other.r && g == other.g && b == other.b;
    }

    bool operator!=(const CRGB& other) const {
        return !(*this == other);
    }

    static const CRGB Black;
};

/**
 * CHSV (Native Mock)
 *
 * 8-bit HSV color struct mimicking FastLED's CHSV for host unit tests.
 */
struct CHSV {
    uint8_t h;
    uint8_t s;
    uint8_t v;

    CHSV(uint8_t h_, uint8_t s_, uint8_t v_) : h(h_), s(s_), v(v_) {}
};

// Deterministic mock encoding: stores (h, s, v) in (r, g, b) when v > 0, or Black when v == 0.
inline void hsv2rgb_spectrum(const CHSV& hsv, CRGB& rgb) {
    if (hsv.v == 0) {
        rgb = CRGB::Black;
    } else {
        rgb = CRGB(hsv.h, hsv.s, hsv.v);
    }
}

inline void fill_solid(CRGB* leds, int numToFill, const CRGB& color) {
    for (int i = 0; i < numToFill; ++i) {
        leds[i] = color;
    }
}

// Global mock state for unit test inspection
extern std::map<uint16_t, CRGB> mockFastLedState;
extern int mockFastLedShowCount;
extern int mockFastLedRegisteredCount;

/**
 * CLEDController (Native Mock)
 *
 * Captures the pixel array snapshot and increments mockFastLedShowCount on showLeds().
 */
class CLEDController {
public:
    CLEDController() : _leds(nullptr), _numLeds(0) {}

    void bind(CRGB* leds, int numLeds) {
        _leds = leds;
        _numLeds = numLeds;
    }

    void showLeds(uint8_t brightness = 255) {
        (void)brightness;
        mockFastLedShowCount++;
        mockFastLedState.clear();
        if (_leds != nullptr) {
            for (int i = 0; i < _numLeds; ++i) {
                mockFastLedState[(uint16_t)i] = _leds[i];
            }
        }
    }

private:
    CRGB* _leds;
    int _numLeds;
};

/**
 * CFastLED (Native Mock)
 *
 * Provides FastLED.addLeds<CHIPSET, PIN, ORDER>() returning a mock CLEDController.
 */
class CFastLED {
public:
    template <typename CHIPSET, int DATA_PIN, EOrder RGB_ORDER>
    CLEDController& addLeds(CRGB* data, int nLeds) {
        (void)DATA_PIN;
        (void)RGB_ORDER;
        mockFastLedRegisteredCount = nLeds;
        _controller.bind(data, nLeds);
        return _controller;
    }

    void show() {
        _controller.showLeds();
    }

private:
    CLEDController _controller;
};

extern CFastLED FastLED;

#endif // FASTLED_H
