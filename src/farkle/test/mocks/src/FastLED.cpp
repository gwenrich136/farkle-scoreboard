#include "FastLED.h"

const CRGB CRGB::Black = CRGB(0, 0, 0);

std::map<uint16_t, CRGB> mockFastLedState;
int mockFastLedShowCount = 0;
int mockFastLedRegisteredCount = 0;

CFastLED FastLED;
