#include <unity.h>
#include <cstring>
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
#define COLOR_TEST_HUE_ORANGE 5462u
#define COLOR_TEST_HUE_YELLOW 10923u
#define COLOR_TEST_HUE_GREEN 21845u
#define COLOR_TEST_HUE_CYAN 32768u
#define COLOR_TEST_HUE_BLUE 43690u
#define COLOR_TEST_HUE_MAGENTA 54613u
#define COLOR_TEST_HUE_SENTINEL 0xFFFFu
#define COLOR_TEST_EXPECTED_PRINT_COUNT_FULL 3u
#define COLOR_TEST_EXPECTED_PRINT_COUNT_PARTIAL 2u
#define COLOR_TEST_EXPECTED_CIRCLE_COUNT_ONE 1u
#define COLOR_TEST_COUNT_ONE 1u
#define COLOR_TEST_EXPECTED_FILLSCREEN_ONE 1
#define COLOR_TEST_EXPECTED_FILLSCREEN_TWO 2
#define COLOR_TEST_EXPECTED_FILLSCREEN_THREE 3
#define COLOR_TEST_EXPECTED_FILLSCREEN_FOUR 4
#define COLOR_TEST_CIRCLE_RADIUS 3
#define COLOR_TEST_IDX_FIRST 0
#define COLOR_TEST_IDX_TITLE 0
#define COLOR_TEST_IDX_DEG 1
#define COLOR_TEST_IDX_HEX 2
#define COLOR_TEST_DYNAMIC_X 0
#define COLOR_TEST_DYNAMIC_TOP_Y 70
#define COLOR_TEST_DYNAMIC_HEIGHT (LCD_HEIGHT - COLOR_TEST_DYNAMIC_TOP_Y)
#define COLOR_TEST_MOCK_CHAR_WIDTH 10
#define COLOR_TEST_MOCK_CHAR_HEIGHT 15
#define COLOR_TEST_DEG_CIRCLE_OFFSET_X 6
#define COLOR_TEST_DEG_CIRCLE_OFFSET_Y 4
#define COLOR_TEST_DEG_GREEN_CHAR_COUNT 3
#define COLOR_TEST_RGB_ZERO 0u
#define COLOR_TEST_RGB_HALF 128u
#define COLOR_TEST_RGB_FULL 255u

// Verifies printColorSelectionScreen renders title, hue degrees with a drawn degree circle
// positioned to the upper-right of the degree text, and standard 0-255 #RRGGBB hex tinted
// in RGB565, treating 0xFFFF as a real hue (not white).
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
    const MockAdafruitPrintCall& degPrint = mockAdafruitPrintCalls[COLOR_TEST_IDX_DEG];
    const MockAdafruitDrawCircleCall& degCircle = mockAdafruitDrawCircleCalls[COLOR_TEST_IDX_FIRST];
    int16_t expectedCircleX = degPrint.x + (COLOR_TEST_DEG_GREEN_CHAR_COUNT * COLOR_TEST_MOCK_CHAR_WIDTH) + COLOR_TEST_DEG_CIRCLE_OFFSET_X;
    int16_t expectedCircleY = degPrint.y - COLOR_TEST_MOCK_CHAR_HEIGHT + COLOR_TEST_DEG_CIRCLE_OFFSET_Y;
    TEST_ASSERT_EQUAL_INT16(expectedCircleX, degCircle.x0);
    TEST_ASSERT_EQUAL_INT16(expectedCircleY, degCircle.y0);
    TEST_ASSERT_GREATER_THAN_INT16(degPrint.x, degCircle.x0);
    TEST_ASSERT_LESS_THAN_INT16(degPrint.y, degCircle.y0);
    TEST_ASSERT_EQUAL_INT16(COLOR_TEST_CIRCLE_RADIUS, degCircle.r);
    TEST_ASSERT_EQUAL_UINT16(expectedGreen565, degCircle.color);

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

// Verifies colorHSVtoRGB888 and printColorSelectionScreen across the remaining HSV sextants
// and mixed hues (Orange 30, Yellow 60, Cyan 180, Blue 240, Magenta 300).
void test_colorHSVtoRGB888_AllSextants(void) {
    struct SextantCase {
        uint16_t hue;
        const char* expectedDeg;
        const char* expectedHex;
        uint8_t r;
        uint8_t g;
        uint8_t b;
    };

    const SextantCase cases[] = {
        { COLOR_TEST_HUE_ORANGE,  "30",  "#FF8000", COLOR_TEST_RGB_FULL, COLOR_TEST_RGB_HALF, COLOR_TEST_RGB_ZERO },
        { COLOR_TEST_HUE_YELLOW,  "60",  "#FFFF00", COLOR_TEST_RGB_FULL, COLOR_TEST_RGB_FULL, COLOR_TEST_RGB_ZERO },
        { COLOR_TEST_HUE_CYAN,    "180", "#00FFFF", COLOR_TEST_RGB_ZERO, COLOR_TEST_RGB_FULL, COLOR_TEST_RGB_FULL },
        { COLOR_TEST_HUE_BLUE,    "240", "#0000FF", COLOR_TEST_RGB_ZERO, COLOR_TEST_RGB_ZERO, COLOR_TEST_RGB_FULL },
        { COLOR_TEST_HUE_MAGENTA, "300", "#FF00FF", COLOR_TEST_RGB_FULL, COLOR_TEST_RGB_ZERO, COLOR_TEST_RGB_FULL }
    };

    for (const SextantCase& testCase : cases) {
        uint8_t r = COLOR_TEST_RGB_ZERO;
        uint8_t g = COLOR_TEST_RGB_ZERO;
        uint8_t b = COLOR_TEST_RGB_ZERO;
        TextDisplayV2::colorHSVtoRGB888(testCase.hue, r, g, b);
        TEST_ASSERT_EQUAL_UINT8(testCase.r, r);
        TEST_ASSERT_EQUAL_UINT8(testCase.g, g);
        TEST_ASSERT_EQUAL_UINT8(testCase.b, b);

        mockAdafruitPrintCalls.clear();
        textDisplayV2->printColorSelectionScreen("Starting Color", testCase.hue);
        // First iteration prints Title + Deg + Hex (3); subsequent iterations print Deg + Hex (2)
        size_t hexIdx = mockAdafruitPrintCalls.size() - COLOR_TEST_COUNT_ONE;
        size_t degIdx = hexIdx - COLOR_TEST_COUNT_ONE;
        TEST_ASSERT_EQUAL_STRING(testCase.expectedDeg, mockAdafruitPrintCalls[degIdx].str.c_str());
        TEST_ASSERT_EQUAL_STRING(testCase.expectedHex, mockAdafruitPrintCalls[hexIdx].str.c_str());
    }
}

// Verifies identical (title, hue) calls skip SPI redraws, changing hue alone refreshes only the
// dynamic readout region with exact erase bounds without fillScreen, changing title triggers a full
// redraw, and COLOR_SELECTION <-> SELECTION mode switches force full redraws (fillScreen).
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
    TEST_ASSERT_EQUAL(fillRectsBeforeHueChange + COLOR_TEST_COUNT_ONE, mockAdafruitFillRectCalls.size());
    const MockAdafruitFillRectCall& eraseRect = mockAdafruitFillRectCalls.back();
    TEST_ASSERT_EQUAL_INT16(COLOR_TEST_DYNAMIC_X, eraseRect.x);
    TEST_ASSERT_EQUAL_INT16(COLOR_TEST_DYNAMIC_TOP_Y, eraseRect.y);
    TEST_ASSERT_EQUAL_INT16(LCD_WIDTH, eraseRect.w);
    TEST_ASSERT_EQUAL_INT16(COLOR_TEST_DYNAMIC_HEIGHT, eraseRect.h);
    TEST_ASSERT_EQUAL_UINT16(ST77XX_BLACK, eraseRect.color);
    TEST_ASSERT_EQUAL(printsAfterFirst + COLOR_TEST_EXPECTED_PRINT_COUNT_PARTIAL, mockAdafruitPrintCalls.size());
    TEST_ASSERT_EQUAL(circlesAfterFirst + COLOR_TEST_EXPECTED_CIRCLE_COUNT_ONE, mockAdafruitDrawCircleCalls.size());

    // Different title -> full redraw (fillScreen incremented)
    textDisplayV2->printColorSelectionScreen("Fine Tune Color", COLOR_TEST_HUE_GREEN);
    TEST_ASSERT_EQUAL(COLOR_TEST_EXPECTED_FILLSCREEN_TWO, mockAdafruitFillScreenCount);

    // Mode switch COLOR_SELECTION -> SELECTION (even with matching title & hue) -> full redraw
    textDisplayV2->printSelectionScreen("Fine Tune Color", "Item", COLOR_TEST_HUE_GREEN);
    TEST_ASSERT_EQUAL(COLOR_TEST_EXPECTED_FILLSCREEN_THREE, mockAdafruitFillScreenCount);

    // Mode switch SELECTION -> COLOR_SELECTION (even with matching title & hue) -> full redraw
    textDisplayV2->printColorSelectionScreen("Fine Tune Color", COLOR_TEST_HUE_GREEN);
    TEST_ASSERT_EQUAL(COLOR_TEST_EXPECTED_FILLSCREEN_FOUR, mockAdafruitFillScreenCount);
}

#define QR_TEST_MIN_QUIET_PX 6
#define QR_TEST_FOOTER_HEIGHT_PX 18
#define QR_TEST_FOOTER_BASELINE_OFFSET_PX 4
#define QR_TEST_FOOTER_BASELINE_Y (LCD_HEIGHT - QR_TEST_FOOTER_BASELINE_OFFSET_PX)
#define QR_TEST_SINGLE_PAGE_INDEX 0u
#define QR_TEST_SINGLE_PAGE_COUNT 1u
#define QR_TEST_MULTI_PAGE_FIRST_INDEX 0u
#define QR_TEST_MULTI_PAGE_SECOND_INDEX 1u
#define QR_TEST_MULTI_PAGE_COUNT 2u
#define QR_TEST_MULTI_PAGE_COUNT_THREE 3u
#define QR_TEST_SINGLE_CANVAS_H LCD_HEIGHT
#define QR_TEST_MULTI_CANVAS_H (LCD_HEIGHT - QR_TEST_FOOTER_HEIGHT_PX)
#define QR_TEST_V6_MODULES 41
#define QR_TEST_V6_SCALE 5
#define QR_TEST_V6_PX (QR_TEST_V6_MODULES * QR_TEST_V6_SCALE)
#define QR_TEST_V6_ORIGIN_SINGLE ((LCD_WIDTH - QR_TEST_V6_PX) / 2)
#define QR_TEST_V6_ORIGIN_Y_MULTI ((QR_TEST_MULTI_CANVAS_H - QR_TEST_V6_PX) / 2)
#define QR_TEST_V6_MIN_QUIET_SINGLE 17
#define QR_TEST_V10_MODULES 57
#define QR_TEST_V10_SCALE_SINGLE 4
#define QR_TEST_V10_PX_SINGLE (QR_TEST_V10_MODULES * QR_TEST_V10_SCALE_SINGLE)
#define QR_TEST_V10_ORIGIN_SINGLE ((LCD_WIDTH - QR_TEST_V10_PX_SINGLE) / 2)
#define QR_TEST_V10_QUIET_SINGLE 6
#define QR_TEST_V10_SCALE_MULTI 3
#define QR_TEST_V10_PX_MULTI (QR_TEST_V10_MODULES * QR_TEST_V10_SCALE_MULTI)
#define QR_TEST_V10_ORIGIN_X_MULTI ((LCD_WIDTH - QR_TEST_V10_PX_MULTI) / 2)
#define QR_TEST_V10_ORIGIN_Y_MULTI ((QR_TEST_MULTI_CANVAS_H - QR_TEST_V10_PX_MULTI) / 2)
#define QR_TEST_V14_MODULES 73
#define QR_TEST_V14_SCALE 3
#define QR_TEST_V14_PX (QR_TEST_V14_MODULES * QR_TEST_V14_SCALE)
#define QR_TEST_V14_ORIGIN_SINGLE ((LCD_WIDTH - QR_TEST_V14_PX) / 2)
#define QR_TEST_V14_MIN_QUIET_SINGLE 10
#define QR_TEST_OVERSIZED_MODULES 230
#define QR_TEST_ZERO_MODULES 0
#define QR_TEST_NEG_MODULES (-5)
#define QR_TEST_ZERO_PAGES 0u
#define QR_TEST_RUN_MODULES 5
#define QR_TEST_RUN_BYTES 4
#define QR_TEST_RUN_SCALE ((LCD_WIDTH - (2 * QR_TEST_MIN_QUIET_PX)) / QR_TEST_RUN_MODULES)
#define QR_TEST_RUN_PX (QR_TEST_RUN_MODULES * QR_TEST_RUN_SCALE)
#define QR_TEST_RUN_ORIGIN ((LCD_WIDTH - QR_TEST_RUN_PX) / 2)
#define QR_TEST_RUN_EXPECTED_DARK_RECTS 6u
#define QR_TEST_RUN_EXPECTED_TOTAL_RECTS 7u
#define QR_TEST_BITMAP_MAX_BYTES ((QR_TEST_V14_MODULES * QR_TEST_V14_MODULES + 7) / 8)
#define QR_TEST_SMALL_MODULES 3
#define QR_TEST_SMALL_BYTES 2
#define QR_TEST_BITS_PER_BYTE 8
#define QR_TEST_BYTE_SHIFT 3
#define QR_TEST_BIT_MASK 7
#define QR_TEST_IDX_ZERO 0
#define QR_TEST_IDX_ONE 1
#define QR_TEST_IDX_TWO 2
#define QR_TEST_IDX_THREE 3
#define QR_TEST_IDX_FOUR 4
#define QR_TEST_IDX_FIVE 5
#define QR_TEST_IDX_SIX 6
#define QR_TEST_COUNT_ZERO 0
#define QR_TEST_COUNT_ONE 1
#define QR_TEST_COUNT_TWO 2
#define QR_TEST_COUNT_THREE 3
#define QR_TEST_COUNT_FOUR 4
#define QR_TEST_COUNT_FIVE 5
#define QR_TEST_COUNT_SIX 6
#define QR_TEST_EXPECTED_CANVAS_RECTS_ONE 1u
#define QR_TEST_RUN_LEN_ONE 1
#define QR_TEST_RUN_LEN_TWO 2
#define QR_TEST_RUN_LEN_THREE 3
#define QR_TEST_RUN_LEN_FIVE 5
#define QR_TEST_FOOTER_CHAR_COUNT 5
#define QR_TEST_FOOTER_MOCK_CHAR_WIDTH 10
#define QR_TEST_FOOTER_EXPECTED_X (LCD_CENTER_X - ((QR_TEST_FOOTER_CHAR_COUNT * QR_TEST_FOOTER_MOCK_CHAR_WIDTH) / 2))
#define QR_TEST_MUTATION_BYTE 0x01u

static void setQrTestModule(uint8_t* bitmap, int modules, int x, int y) {
    int bitIdx = (y * modules) + x;
    bitmap[bitIdx >> QR_TEST_BYTE_SHIFT] |= static_cast<uint8_t>(1u << (bitIdx & QR_TEST_BIT_MASK));
}

// Verifies single-page drawQRCode clears to pure white with no footer text and matches exact
// integer scaling, centering, and quiet-zone geometry for V6 (41), V10 (57), and V14 (73).
void test_drawQRCode_SinglePageGeometry(void) {
    struct GeometryCase {
        int modules;
        int expectedScale;
        int expectedOrigin;
        int minQuiet;
    };

    const GeometryCase cases[] = {
        { QR_TEST_V6_MODULES,  QR_TEST_V6_SCALE,         QR_TEST_V6_ORIGIN_SINGLE,  QR_TEST_V6_MIN_QUIET_SINGLE },
        { QR_TEST_V10_MODULES, QR_TEST_V10_SCALE_SINGLE, QR_TEST_V10_ORIGIN_SINGLE, QR_TEST_V10_QUIET_SINGLE },
        { QR_TEST_V14_MODULES, QR_TEST_V14_SCALE,        QR_TEST_V14_ORIGIN_SINGLE, QR_TEST_V14_MIN_QUIET_SINGLE }
    };

    for (const GeometryCase& testCase : cases) {
        mockAdafruitPrintCalls.clear();
        mockAdafruitFillRectCalls.clear();
        mockAdafruitFillScreenCount = QR_TEST_COUNT_ZERO;

        uint8_t bitmap[QR_TEST_BITMAP_MAX_BYTES];
        memset(bitmap, QR_TEST_COUNT_ZERO, sizeof(bitmap));
        setQrTestModule(bitmap, testCase.modules, QR_TEST_IDX_ZERO, QR_TEST_IDX_ZERO);
        setQrTestModule(bitmap, testCase.modules, testCase.modules - QR_TEST_COUNT_ONE, testCase.modules - QR_TEST_COUNT_ONE);

        textDisplayV2->drawQRCode(bitmap, testCase.modules);

        TEST_ASSERT_EQUAL(QR_TEST_COUNT_ONE, mockAdafruitFillScreenCount);
        TEST_ASSERT_EQUAL(QR_TEST_COUNT_ZERO, mockAdafruitPrintCalls.size());
        TEST_ASSERT_EQUAL(QR_TEST_COUNT_THREE, mockAdafruitFillRectCalls.size());

        // First fillRect originates from fillScreen(ST77XX_WHITE)
        const MockAdafruitFillRectCall& bgRect = mockAdafruitFillRectCalls[QR_TEST_IDX_ZERO];
        TEST_ASSERT_EQUAL_INT16(QR_TEST_COUNT_ZERO, bgRect.x);
        TEST_ASSERT_EQUAL_INT16(QR_TEST_COUNT_ZERO, bgRect.y);
        TEST_ASSERT_EQUAL_INT16(LCD_WIDTH, bgRect.w);
        TEST_ASSERT_EQUAL_INT16(LCD_HEIGHT, bgRect.h);
        TEST_ASSERT_EQUAL_UINT16(ST77XX_WHITE, bgRect.color);

        const int expectedCornerOffset = (testCase.modules - QR_TEST_COUNT_ONE) * testCase.expectedScale;
        const int expectedQrPx = testCase.modules * testCase.expectedScale;

        const MockAdafruitFillRectCall& topLeft = mockAdafruitFillRectCalls[QR_TEST_IDX_ONE];
        TEST_ASSERT_EQUAL_INT16(testCase.expectedOrigin, topLeft.x);
        TEST_ASSERT_EQUAL_INT16(testCase.expectedOrigin, topLeft.y);
        TEST_ASSERT_EQUAL_INT16(testCase.expectedScale, topLeft.w);
        TEST_ASSERT_EQUAL_INT16(testCase.expectedScale, topLeft.h);
        TEST_ASSERT_EQUAL_UINT16(ST77XX_BLACK, topLeft.color);

        const MockAdafruitFillRectCall& bottomRight = mockAdafruitFillRectCalls[QR_TEST_IDX_TWO];
        TEST_ASSERT_EQUAL_INT16(testCase.expectedOrigin + expectedCornerOffset, bottomRight.x);
        TEST_ASSERT_EQUAL_INT16(testCase.expectedOrigin + expectedCornerOffset, bottomRight.y);
        TEST_ASSERT_EQUAL_INT16(testCase.expectedScale, bottomRight.w);
        TEST_ASSERT_EQUAL_INT16(testCase.expectedScale, bottomRight.h);
        TEST_ASSERT_EQUAL_UINT16(ST77XX_BLACK, bottomRight.color);

        TEST_ASSERT_GREATER_OR_EQUAL_INT(testCase.minQuiet, topLeft.x);
        TEST_ASSERT_GREATER_OR_EQUAL_INT(testCase.minQuiet, LCD_WIDTH - (testCase.expectedOrigin + expectedQrPx));
        TEST_ASSERT_GREATER_OR_EQUAL_INT(testCase.minQuiet, topLeft.y);
        TEST_ASSERT_GREATER_OR_EQUAL_INT(testCase.minQuiet, LCD_HEIGHT - (testCase.expectedOrigin + expectedQrPx));
    }
}

// Verifies consecutive dark modules on each row merge into single fillRect calls while
// isolated modules stay 1-module wide, empty rows emit nothing, and rows never merge vertically.
void test_drawQRCode_HorizontalRunMerging(void) {
    uint8_t bitmap[QR_TEST_RUN_BYTES];
    memset(bitmap, QR_TEST_COUNT_ZERO, sizeof(bitmap));

    // Row 0: 11101 -> runs (0, len=3), (4, len=1)
    setQrTestModule(bitmap, QR_TEST_RUN_MODULES, QR_TEST_IDX_ZERO, QR_TEST_IDX_ZERO);
    setQrTestModule(bitmap, QR_TEST_RUN_MODULES, QR_TEST_IDX_ONE, QR_TEST_IDX_ZERO);
    setQrTestModule(bitmap, QR_TEST_RUN_MODULES, QR_TEST_IDX_TWO, QR_TEST_IDX_ZERO);
    setQrTestModule(bitmap, QR_TEST_RUN_MODULES, QR_TEST_IDX_FOUR, QR_TEST_IDX_ZERO);
    // Row 1: 00000 -> no rects
    // Row 2: 10110 -> runs (0, len=1), (2, len=2)
    setQrTestModule(bitmap, QR_TEST_RUN_MODULES, QR_TEST_IDX_ZERO, QR_TEST_IDX_TWO);
    setQrTestModule(bitmap, QR_TEST_RUN_MODULES, QR_TEST_IDX_TWO, QR_TEST_IDX_TWO);
    setQrTestModule(bitmap, QR_TEST_RUN_MODULES, QR_TEST_IDX_THREE, QR_TEST_IDX_TWO);
    // Row 3: 11111 -> run (0, len=5)
    for (int col = QR_TEST_IDX_ZERO; col < QR_TEST_RUN_MODULES; col++) {
        setQrTestModule(bitmap, QR_TEST_RUN_MODULES, col, QR_TEST_IDX_THREE);
    }
    // Row 4: 00001 -> run (4, len=1)
    setQrTestModule(bitmap, QR_TEST_RUN_MODULES, QR_TEST_IDX_FOUR, QR_TEST_IDX_FOUR);

    textDisplayV2->drawQRCode(bitmap, QR_TEST_RUN_MODULES);

    TEST_ASSERT_EQUAL(QR_TEST_COUNT_ONE, mockAdafruitFillScreenCount);
    TEST_ASSERT_EQUAL(QR_TEST_RUN_EXPECTED_TOTAL_RECTS, mockAdafruitFillRectCalls.size());

    struct ExpectedRun {
        int col;
        int row;
        int len;
    };

    const ExpectedRun expectedRuns[QR_TEST_RUN_EXPECTED_DARK_RECTS] = {
        { QR_TEST_IDX_ZERO, QR_TEST_IDX_ZERO,  QR_TEST_RUN_LEN_THREE },
        { QR_TEST_IDX_FOUR, QR_TEST_IDX_ZERO,  QR_TEST_RUN_LEN_ONE },
        { QR_TEST_IDX_ZERO, QR_TEST_IDX_TWO,   QR_TEST_RUN_LEN_ONE },
        { QR_TEST_IDX_TWO,  QR_TEST_IDX_TWO,   QR_TEST_RUN_LEN_TWO },
        { QR_TEST_IDX_ZERO, QR_TEST_IDX_THREE, QR_TEST_RUN_LEN_FIVE },
        { QR_TEST_IDX_FOUR, QR_TEST_IDX_FOUR,  QR_TEST_RUN_LEN_ONE }
    };

    for (size_t i = QR_TEST_IDX_ZERO; i < QR_TEST_RUN_EXPECTED_DARK_RECTS; i++) {
        const MockAdafruitFillRectCall& rect = mockAdafruitFillRectCalls[i + QR_TEST_EXPECTED_CANVAS_RECTS_ONE];
        TEST_ASSERT_EQUAL_INT16(QR_TEST_RUN_ORIGIN + (expectedRuns[i].col * QR_TEST_RUN_SCALE), rect.x);
        TEST_ASSERT_EQUAL_INT16(QR_TEST_RUN_ORIGIN + (expectedRuns[i].row * QR_TEST_RUN_SCALE), rect.y);
        TEST_ASSERT_EQUAL_INT16(expectedRuns[i].len * QR_TEST_RUN_SCALE, rect.w);
        TEST_ASSERT_EQUAL_INT16(QR_TEST_RUN_SCALE, rect.h);
        TEST_ASSERT_EQUAL_UINT16(ST77XX_BLACK, rect.color);
    }
}

// Verifies calling drawQRCode with identical bitmap content and pagination metadata skips
// fillScreen and fillRect redraws via FNV-1a state caching.
void test_drawQRCode_CachingSkipsRedundantRedraw(void) {
    uint8_t bitmap[QR_TEST_SMALL_BYTES] = { QR_TEST_MUTATION_BYTE, QR_TEST_COUNT_ZERO };

    textDisplayV2->drawQRCode(bitmap, QR_TEST_SMALL_MODULES, QR_TEST_SINGLE_PAGE_INDEX, QR_TEST_SINGLE_PAGE_COUNT);
    const int fillScreensAfterFirst = mockAdafruitFillScreenCount;
    const size_t fillRectsAfterFirst = mockAdafruitFillRectCalls.size();
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_ONE, fillScreensAfterFirst);
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_TWO, fillRectsAfterFirst);

    textDisplayV2->drawQRCode(bitmap, QR_TEST_SMALL_MODULES, QR_TEST_SINGLE_PAGE_INDEX, QR_TEST_SINGLE_PAGE_COUNT);
    TEST_ASSERT_EQUAL(fillScreensAfterFirst, mockAdafruitFillScreenCount);
    TEST_ASSERT_EQUAL(fillRectsAfterFirst, mockAdafruitFillRectCalls.size());
}

// Verifies cache invalidation on in-place bitmap mutation (same pointer), pageIndex change,
// pageCount change, and MESSAGE <-> QR_CODE mode switching.
void test_drawQRCode_CacheInvalidation(void) {
    uint8_t bitmap[QR_TEST_SMALL_BYTES] = { QR_TEST_MUTATION_BYTE, QR_TEST_COUNT_ZERO };

    textDisplayV2->drawQRCode(bitmap, QR_TEST_SMALL_MODULES, QR_TEST_SINGLE_PAGE_INDEX, QR_TEST_SINGLE_PAGE_COUNT);
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_ONE, mockAdafruitFillScreenCount);

    // Mutate same pointer in place -> FNV-1a hash must change and trigger redraw
    setQrTestModule(bitmap, QR_TEST_SMALL_MODULES, QR_TEST_IDX_TWO, QR_TEST_IDX_TWO);
    textDisplayV2->drawQRCode(bitmap, QR_TEST_SMALL_MODULES, QR_TEST_SINGLE_PAGE_INDEX, QR_TEST_SINGLE_PAGE_COUNT);
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_TWO, mockAdafruitFillScreenCount);

    // Change pageCount -> must redraw
    textDisplayV2->drawQRCode(bitmap, QR_TEST_SMALL_MODULES, QR_TEST_MULTI_PAGE_FIRST_INDEX, QR_TEST_MULTI_PAGE_COUNT);
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_THREE, mockAdafruitFillScreenCount);

    // Change pageIndex -> must redraw
    textDisplayV2->drawQRCode(bitmap, QR_TEST_SMALL_MODULES, QR_TEST_MULTI_PAGE_SECOND_INDEX, QR_TEST_MULTI_PAGE_COUNT);
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_FOUR, mockAdafruitFillScreenCount);

    // Change pageCount with same pageIndex -> must redraw
    textDisplayV2->drawQRCode(bitmap, QR_TEST_SMALL_MODULES, QR_TEST_MULTI_PAGE_SECOND_INDEX, QR_TEST_MULTI_PAGE_COUNT_THREE);
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_FIVE, mockAdafruitFillScreenCount);

    // Mode switch QR_CODE -> MESSAGE -> QR_CODE forces redraw even with identical QR parameters
    textDisplayV2->print("Switching");
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_SIX, mockAdafruitFillScreenCount);

    textDisplayV2->drawQRCode(bitmap, QR_TEST_SMALL_MODULES, QR_TEST_MULTI_PAGE_SECOND_INDEX, QR_TEST_MULTI_PAGE_COUNT_THREE);
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_SIX + QR_TEST_COUNT_ONE, mockAdafruitFillScreenCount);
}

// Verifies multi-page QR rendering reserves QR_PAGE_FOOTER_HEIGHT_PX when scaling and centering
// (reducing V10 scale from 4 to 3) and prints centered "1 / 2" in ST77XX_BLACK with FreeSans9pt7b
// strictly below the QR quiet zone.
void test_drawQRCode_MultiPageFooterAndHeightAdjustment(void) {
    uint8_t v6Bitmap[QR_TEST_BITMAP_MAX_BYTES];
    memset(v6Bitmap, QR_TEST_COUNT_ZERO, sizeof(v6Bitmap));
    setQrTestModule(v6Bitmap, QR_TEST_V6_MODULES, QR_TEST_IDX_ZERO, QR_TEST_IDX_ZERO);
    setQrTestModule(v6Bitmap, QR_TEST_V6_MODULES, QR_TEST_V6_MODULES - QR_TEST_COUNT_ONE, QR_TEST_V6_MODULES - QR_TEST_COUNT_ONE);

    textDisplayV2->drawQRCode(v6Bitmap, QR_TEST_V6_MODULES, QR_TEST_MULTI_PAGE_FIRST_INDEX, QR_TEST_MULTI_PAGE_COUNT);

    TEST_ASSERT_EQUAL(QR_TEST_COUNT_ONE, mockAdafruitFillScreenCount);
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_ONE, mockAdafruitPrintCalls.size());
    const MockAdafruitPrintCall& footer = mockAdafruitPrintCalls[QR_TEST_IDX_ZERO];
    TEST_ASSERT_EQUAL_STRING("1 / 2", footer.str.c_str());
    TEST_ASSERT_EQUAL_UINT16(ST77XX_BLACK, footer.color);
    TEST_ASSERT_TRUE(footer.font == &FreeSans9pt7b);
    TEST_ASSERT_EQUAL_INT16(QR_TEST_FOOTER_EXPECTED_X, footer.x);
    TEST_ASSERT_EQUAL_INT16(QR_TEST_FOOTER_BASELINE_Y, footer.y);

    const MockAdafruitFillRectCall& v6TopLeft = mockAdafruitFillRectCalls[QR_TEST_IDX_ONE];
    TEST_ASSERT_EQUAL_INT16(QR_TEST_V6_ORIGIN_SINGLE, v6TopLeft.x);
    TEST_ASSERT_EQUAL_INT16(QR_TEST_V6_ORIGIN_Y_MULTI, v6TopLeft.y);
    TEST_ASSERT_EQUAL_INT16(QR_TEST_V6_SCALE, v6TopLeft.w);
    TEST_ASSERT_GREATER_OR_EQUAL_INT(QR_TEST_MIN_QUIET_PX, QR_TEST_MULTI_CANVAS_H - (QR_TEST_V6_ORIGIN_Y_MULTI + QR_TEST_V6_PX));

    // V10 drops from scale 4 (single page) to scale 3 (multi-page) once the footer strip is reserved
    mockAdafruitPrintCalls.clear();
    mockAdafruitFillRectCalls.clear();
    mockAdafruitFillScreenCount = QR_TEST_COUNT_ZERO;

    uint8_t v10Bitmap[QR_TEST_BITMAP_MAX_BYTES];
    memset(v10Bitmap, QR_TEST_COUNT_ZERO, sizeof(v10Bitmap));
    setQrTestModule(v10Bitmap, QR_TEST_V10_MODULES, QR_TEST_IDX_ZERO, QR_TEST_IDX_ZERO);

    textDisplayV2->drawQRCode(v10Bitmap, QR_TEST_V10_MODULES, QR_TEST_MULTI_PAGE_FIRST_INDEX, QR_TEST_MULTI_PAGE_COUNT);

    TEST_ASSERT_EQUAL(QR_TEST_COUNT_ONE, mockAdafruitFillScreenCount);
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_TWO, mockAdafruitFillRectCalls.size());
    const MockAdafruitFillRectCall& v10TopLeft = mockAdafruitFillRectCalls[QR_TEST_IDX_ONE];
    TEST_ASSERT_EQUAL_INT16(QR_TEST_V10_ORIGIN_X_MULTI, v10TopLeft.x);
    TEST_ASSERT_EQUAL_INT16(QR_TEST_V10_ORIGIN_Y_MULTI, v10TopLeft.y);
    TEST_ASSERT_EQUAL_INT16(QR_TEST_V10_SCALE_MULTI, v10TopLeft.w);
    TEST_ASSERT_EQUAL_INT16(QR_TEST_V10_SCALE_MULTI, v10TopLeft.h);
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_ONE, mockAdafruitPrintCalls.size());
    TEST_ASSERT_EQUAL_STRING("1 / 2", mockAdafruitPrintCalls[QR_TEST_IDX_ZERO].str.c_str());
}

// Verifies nullptr bitmap, zero/negative module counts, zero pageCount, and oversized unscalable
// matrices are safe no-ops that do not touch the display or disturb existing cached QR state.
void test_drawQRCode_InvalidInputsAreNoOps(void) {
    uint8_t bitmap[QR_TEST_SMALL_BYTES] = { QR_TEST_MUTATION_BYTE, QR_TEST_COUNT_ZERO };

    // Establish valid cached QR state first
    textDisplayV2->drawQRCode(bitmap, QR_TEST_SMALL_MODULES, QR_TEST_SINGLE_PAGE_INDEX, QR_TEST_SINGLE_PAGE_COUNT);
    mockAdafruitPrintCalls.clear();
    mockAdafruitFillRectCalls.clear();
    mockAdafruitFillScreenCount = QR_TEST_COUNT_ZERO;

    textDisplayV2->drawQRCode(nullptr, QR_TEST_SMALL_MODULES, QR_TEST_SINGLE_PAGE_INDEX, QR_TEST_SINGLE_PAGE_COUNT);
    textDisplayV2->drawQRCode(bitmap, QR_TEST_ZERO_MODULES, QR_TEST_SINGLE_PAGE_INDEX, QR_TEST_SINGLE_PAGE_COUNT);
    textDisplayV2->drawQRCode(bitmap, QR_TEST_NEG_MODULES, QR_TEST_SINGLE_PAGE_INDEX, QR_TEST_SINGLE_PAGE_COUNT);
    textDisplayV2->drawQRCode(bitmap, QR_TEST_SMALL_MODULES, QR_TEST_SINGLE_PAGE_INDEX, QR_TEST_ZERO_PAGES);
    textDisplayV2->drawQRCode(bitmap, QR_TEST_OVERSIZED_MODULES, QR_TEST_SINGLE_PAGE_INDEX, QR_TEST_SINGLE_PAGE_COUNT);

    TEST_ASSERT_EQUAL(QR_TEST_COUNT_ZERO, mockAdafruitFillScreenCount);
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_ZERO, mockAdafruitFillRectCalls.size());
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_ZERO, mockAdafruitPrintCalls.size());

    // Original valid call should still hit the cache untouched
    textDisplayV2->drawQRCode(bitmap, QR_TEST_SMALL_MODULES, QR_TEST_SINGLE_PAGE_INDEX, QR_TEST_SINGLE_PAGE_COUNT);
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_ZERO, mockAdafruitFillScreenCount);
    TEST_ASSERT_EQUAL(QR_TEST_COUNT_ZERO, mockAdafruitFillRectCalls.size());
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
    RUN_TEST(test_colorHSVtoRGB888_AllSextants);
    RUN_TEST(test_printColorSelectionScreen_caching);
    RUN_TEST(test_drawQRCode_SinglePageGeometry);
    RUN_TEST(test_drawQRCode_HorizontalRunMerging);
    RUN_TEST(test_drawQRCode_CachingSkipsRedundantRedraw);
    RUN_TEST(test_drawQRCode_CacheInvalidation);
    RUN_TEST(test_drawQRCode_MultiPageFooterAndHeightAdjustment);
    RUN_TEST(test_drawQRCode_InvalidInputsAreNoOps);
    UNITY_END();
    return 0;
}
