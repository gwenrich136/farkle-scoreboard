#include "Adafruit_GFX.h"

std::vector<MockAdafruitPrintCall> mockAdafruitPrintCalls;
std::vector<MockAdafruitDrawLineCall> mockAdafruitDrawLineCalls;
std::vector<MockAdafruitFillRectCall> mockAdafruitFillRectCalls;
std::vector<MockAdafruitDrawCircleCall> mockAdafruitDrawCircleCalls;
int mockAdafruitInitCount = 0;
int mockAdafruitSetRotationCount = 0;
int mockAdafruitFillScreenCount = 0;

// Dummy Font definition
const GFXfont FreeSans9pt7b = {nullptr, nullptr, 0x20, 0x7E, 22};
const GFXfont FreeSans12pt7b = {nullptr, nullptr, 0x20, 0x7E, 28};
const GFXfont FreeSans18pt7b = {nullptr, nullptr, 0x20, 0x7E, 44};
