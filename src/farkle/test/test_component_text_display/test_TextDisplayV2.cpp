#include <unity.h>
#include "TextDisplayV2.h"
#include "Adafruit_ST7789.h"
#include "Adafruit_GFX.h"

// Access to mock variables from Adafruit_GFX.cpp
extern std::vector<MockAdafruitPrintCall> mockAdafruitPrintCalls;
extern std::vector<MockAdafruitDrawLineCall> mockAdafruitDrawLineCalls;
extern std::vector<MockAdafruitFillRectCall> mockAdafruitFillRectCalls;
extern std::vector<MockAdafruitDrawCircleCall> mockAdafruitDrawCircleCalls;
extern int mockAdafruitInitCount;
extern int mockAdafruitSetRotationCount;
extern int mockAdafruitFillScreenCount;

TextDisplayV2* textDisplayV2 = nullptr;

void setUp(void) {
    mockAdafruitPrintCalls.clear();
    mockAdafruitDrawLineCalls.clear();
    mockAdafruitFillRectCalls.clear();
    mockAdafruitDrawCircleCalls.clear();
    mockAdafruitInitCount = 0;
    mockAdafruitSetRotationCount = 0;
    mockAdafruitFillScreenCount = 0;

    if (textDisplayV2) delete textDisplayV2;
    // A4=A4, A5=A5, D7=7, D8=8
    textDisplayV2 = new TextDisplayV2(A4, A5, 7, 8);
}

void tearDown(void) {
    if (textDisplayV2) {
        delete textDisplayV2;
        textDisplayV2 = nullptr;
    }
}

void test_begin(void) {
    textDisplayV2->begin();
    TEST_ASSERT_EQUAL(1, mockAdafruitInitCount);
    TEST_ASSERT_EQUAL(1, mockAdafruitSetRotationCount);
    TEST_ASSERT_EQUAL(1, mockAdafruitFillScreenCount); // From the initial fillScreen
}

void test_print(void) {
    textDisplayV2->print("Hello V2");

    // 1 call to print
    TEST_ASSERT_EQUAL(1, mockAdafruitPrintCalls.size());
    if (!mockAdafruitPrintCalls.empty()) {
        TEST_ASSERT_EQUAL_STRING("Hello V2", mockAdafruitPrintCalls[0].str.c_str());
        TEST_ASSERT_EQUAL(ST77XX_WHITE, mockAdafruitPrintCalls[0].color);
    }
}

void test_print_caching(void) {
    textDisplayV2->print("Hello V2");
    int initialCalls = mockAdafruitPrintCalls.size();

    textDisplayV2->print("Hello V2"); // Should be cached
    TEST_ASSERT_EQUAL(initialCalls, mockAdafruitPrintCalls.size());

    textDisplayV2->print("World V2"); // Should update
    TEST_ASSERT_EQUAL(initialCalls + 1, mockAdafruitPrintCalls.size());
    if (!mockAdafruitPrintCalls.empty()) {
        TEST_ASSERT_EQUAL_STRING("World V2", mockAdafruitPrintCalls.back().str.c_str());
    }
}

void test_printSelectionScreen(void) {
    textDisplayV2->printSelectionScreen("Select Player", "Player 1", 0x1234);

    // Verify strings (Title, Item)
    TEST_ASSERT_EQUAL(2, mockAdafruitPrintCalls.size());
    if (mockAdafruitPrintCalls.size() >= 2) {
        TEST_ASSERT_EQUAL_STRING("Select Player", mockAdafruitPrintCalls[0].str.c_str());
        TEST_ASSERT_EQUAL_STRING("Player 1", mockAdafruitPrintCalls[1].str.c_str());
    }

    // Verify arrows (2 lines per arrow side, 3 thickness lines per side, 2 sides, 2 arrows = 12 lines)
    TEST_ASSERT_EQUAL(12, mockAdafruitDrawLineCalls.size());
}

void test_mode_switching(void) {
    textDisplayV2->print("Hello");
    int callsAfterPrint = mockAdafruitPrintCalls.size();

    // Switch to selection screen with same text content in item
    textDisplayV2->printSelectionScreen("Title", "Hello");
    // Should trigger update because mode changed
    TEST_ASSERT_TRUE(mockAdafruitPrintCalls.size() > callsAfterPrint);

    int callsAfterSelection = mockAdafruitPrintCalls.size();

    // Switch back to print with same text as previous print
    textDisplayV2->print("Hello");
    // Should trigger update because mode changed
    TEST_ASSERT_TRUE(mockAdafruitPrintCalls.size() > callsAfterSelection);
}

void test_selection_screen_caching(void) {
    textDisplayV2->printSelectionScreen("Title", "Item");
    int initialCalls = mockAdafruitPrintCalls.size();

    textDisplayV2->printSelectionScreen("Title", "Item");
    TEST_ASSERT_EQUAL(initialCalls, mockAdafruitPrintCalls.size());

    textDisplayV2->printSelectionScreen("Title", "Item 2");
    TEST_ASSERT_TRUE(mockAdafruitPrintCalls.size() > initialCalls);
}

void test_colorHSVtoRGB565(void) {
    // Basic test to verify compilation and some expected outputs
    // Hue 0 = Red
    uint16_t red = TextDisplayV2::colorHSVtoRGB565(0);
    // Red in RGB565 is 0xF800 (or close due to float math)
    TEST_ASSERT_TRUE((red & 0xF800) == 0xF800);
}

#define COLOR_TEST_HUE_RED 0u
#define COLOR_TEST_HUE_GREEN 21845u
#define COLOR_TEST_HUE_SENTINEL 0xFFFFu
#define COLOR_TEST_EXPECTED_PRINT_COUNT_FULL 3u
#define COLOR_TEST_EXPECTED_PRINT_COUNT_PARTIAL 2u
#define COLOR_TEST_EXPECTED_CIRCLE_COUNT_ONE 1u
#define COLOR_TEST_EXPECTED_FILLSCREEN_ONE 1
#define COLOR_TEST_EXPECTED_FILLSCREEN_TWO 2
#define COLOR_TEST_CIRCLE_RADIUS 3
#define COLOR_TEST_IDX_TITLE 0
#define COLOR_TEST_IDX_DEG 1
#define COLOR_TEST_IDX_HEX 2

// Verifies printColorSelectionScreen renders title, hue degrees with a drawn degree circle,
// and standard 0-255 #RRGGBB hex tinted in RGB565, treating 0xFFFF as a real hue (not white).
void test_printColorSelectionScreen(void) {
    textDisplayV2->printColorSelectionScreen("Starting Color", COLOR_TEST_HUE_GREEN);

    uint16_t expectedGreen565 = TextDisplayV2::colorHSVtoRGB565(COLOR_TEST_HUE_GREEN);
    TEST_ASSERT_EQUAL(COLOR_TEST_EXPECTED_PRINT_COUNT_FULL, mockAdafruitPrintCalls.size());
    TEST_ASSERT_EQUAL_STRING("Starting Color", mockAdafruitPrintCalls[COLOR_TEST_IDX_TITLE].str.c_str());
    TEST_ASSERT_EQUAL_UINT16(ST77XX_WHITE, mockAdafruitPrintCalls[COLOR_TEST_IDX_TITLE].color);
    TEST_ASSERT_EQUAL_STRING("120", mockAdafruitPrintCalls[COLOR_TEST_IDX_DEG].str.c_str());
    TEST_ASSERT_EQUAL_UINT16(expectedGreen565, mockAdafruitPrintCalls[COLOR_TEST_IDX_DEG].color);
    TEST_ASSERT_EQUAL_STRING("#00FF00", mockAdafruitPrintCalls[COLOR_TEST_IDX_HEX].str.c_str());
    TEST_ASSERT_EQUAL_UINT16(expectedGreen565, mockAdafruitPrintCalls[COLOR_TEST_IDX_HEX].color);

    TEST_ASSERT_EQUAL(COLOR_TEST_EXPECTED_CIRCLE_COUNT_ONE, mockAdafruitDrawCircleCalls.size());
    TEST_ASSERT_EQUAL_INT16(COLOR_TEST_CIRCLE_RADIUS, mockAdafruitDrawCircleCalls[0].r);
    TEST_ASSERT_EQUAL_UINT16(expectedGreen565, mockAdafruitDrawCircleCalls[0].color);

    // 0xFFFF must be treated as a real HSV hue (~360 deg -> 0 deg red), never ST77XX_WHITE
    mockAdafruitPrintCalls.clear();
    mockAdafruitDrawCircleCalls.clear();
    textDisplayV2->printColorSelectionScreen("Fine Tune Color", COLOR_TEST_HUE_SENTINEL);

    uint16_t expectedRed565 = TextDisplayV2::colorHSVtoRGB565(COLOR_TEST_HUE_SENTINEL);
    TEST_ASSERT_NOT_EQUAL(ST77XX_WHITE, expectedRed565);
    TEST_ASSERT_EQUAL(COLOR_TEST_EXPECTED_PRINT_COUNT_FULL, mockAdafruitPrintCalls.size());
    TEST_ASSERT_EQUAL_STRING("Fine Tune Color", mockAdafruitPrintCalls[COLOR_TEST_IDX_TITLE].str.c_str());
    TEST_ASSERT_EQUAL_STRING("0", mockAdafruitPrintCalls[COLOR_TEST_IDX_DEG].str.c_str());
    TEST_ASSERT_EQUAL_UINT16(expectedRed565, mockAdafruitPrintCalls[COLOR_TEST_IDX_DEG].color);
    TEST_ASSERT_EQUAL_STRING("#FF0000", mockAdafruitPrintCalls[COLOR_TEST_IDX_HEX].str.c_str());
    TEST_ASSERT_EQUAL_UINT16(expectedRed565, mockAdafruitPrintCalls[COLOR_TEST_IDX_HEX].color);
    TEST_ASSERT_EQUAL(COLOR_TEST_EXPECTED_CIRCLE_COUNT_ONE, mockAdafruitDrawCircleCalls.size());
}

// Verifies identical (title, hue) calls skip SPI redraws, changing hue alone refreshes only the
// dynamic readout region without fillScreen, and changing title triggers a full redraw.
void test_printColorSelectionScreen_caching(void) {
    textDisplayV2->printColorSelectionScreen("Starting Color", COLOR_TEST_HUE_RED);
    size_t printsAfterFirst = mockAdafruitPrintCalls.size();
    size_t circlesAfterFirst = mockAdafruitDrawCircleCalls.size();
    TEST_ASSERT_EQUAL(COLOR_TEST_EXPECTED_FILLSCREEN_ONE, mockAdafruitFillScreenCount);

    // Exact duplicate call -> no SPI redraw
    textDisplayV2->printColorSelectionScreen("Starting Color", COLOR_TEST_HUE_RED);
    TEST_ASSERT_EQUAL(printsAfterFirst, mockAdafruitPrintCalls.size());
    TEST_ASSERT_EQUAL(circlesAfterFirst, mockAdafruitDrawCircleCalls.size());
    TEST_ASSERT_EQUAL(COLOR_TEST_EXPECTED_FILLSCREEN_ONE, mockAdafruitFillScreenCount);

    // Same title, different hue -> partial redraw (fillRect for dynamic region, no fillScreen, only deg + hex printed)
    size_t fillRectsBeforeHueChange = mockAdafruitFillRectCalls.size();
    textDisplayV2->printColorSelectionScreen("Starting Color", COLOR_TEST_HUE_GREEN);
    TEST_ASSERT_EQUAL(COLOR_TEST_EXPECTED_FILLSCREEN_ONE, mockAdafruitFillScreenCount);
    TEST_ASSERT_EQUAL(fillRectsBeforeHueChange + 1, mockAdafruitFillRectCalls.size());
    TEST_ASSERT_EQUAL(printsAfterFirst + COLOR_TEST_EXPECTED_PRINT_COUNT_PARTIAL, mockAdafruitPrintCalls.size());
    TEST_ASSERT_EQUAL(circlesAfterFirst + COLOR_TEST_EXPECTED_CIRCLE_COUNT_ONE, mockAdafruitDrawCircleCalls.size());

    // Different title -> full redraw (fillScreen incremented)
    textDisplayV2->printColorSelectionScreen("Fine Tune Color", COLOR_TEST_HUE_GREEN);
    TEST_ASSERT_EQUAL(COLOR_TEST_EXPECTED_FILLSCREEN_TWO, mockAdafruitFillScreenCount);
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_begin);
    RUN_TEST(test_print);
    RUN_TEST(test_print_caching);
    RUN_TEST(test_printSelectionScreen);
    RUN_TEST(test_mode_switching);
    RUN_TEST(test_selection_screen_caching);
    RUN_TEST(test_colorHSVtoRGB565);
    RUN_TEST(test_printColorSelectionScreen);
    RUN_TEST(test_printColorSelectionScreen_caching);
    UNITY_END();
    return 0;
}
