#include <unity.h>
#include <map>
#include <vector>
#include <iostream>
#include "LedProgressGrid.h"
#include "BrightnessScale.h"
#include "Adafruit_NeoPixel.h"
#include "Arduino.h"

// Hardware & Dimension Constants
#define TEST_NEOPIXEL_PIN 6
#define EXPECTED_GRID_ROWS 8
#define EXPECTED_GRID_COLS 10
#define EXPECTED_GRID_NUM_PIXELS 80

// Row & Column Coordinates for Serpentine Mapping Verification
#define ROW_0 0
#define ROW_1 1
#define ROW_2 2
#define ROW_3 3
#define ROW_7 7
#define COL_0 0
#define COL_4 4
#define COL_5 5
#define COL_6 6
#define COL_9 9

// Expected Serpentine Pixel Indices (Even rows: Right-to-Left, Odd rows: Left-to-Right)
#define PIXEL_INDEX_R0_C9 0
#define PIXEL_INDEX_R0_C2 7
#define PIXEL_INDEX_R0_C1 8
#define PIXEL_INDEX_R0_C0 9
#define PIXEL_INDEX_R1_C0 10
#define PIXEL_INDEX_R1_C1 11
#define PIXEL_INDEX_R1_C2 12
#define PIXEL_INDEX_R1_C9 19
#define PIXEL_INDEX_R2_C9 20
#define PIXEL_INDEX_R2_C0 29
#define PIXEL_INDEX_R7_C0 70
#define PIXEL_INDEX_R7_C9 79
#define PIXEL_INDEX_OUT_OF_BOUNDS 80
#define PIXEL_NOT_SET 0
#define PIXEL_IS_SET 1

// Score & Timing Constants
#define TEST_HUE 0
#define TEST_TARGET_SCORE_DEFAULT 10000
#define TEST_TARGET_SCORE_LOW 1000
#define TEST_SCORE_ZERO 0
#define TEST_SCORE_500 500
#define TEST_SCORE_1000 1000
#define TEST_SCORE_1100 1100
#define TEST_SCORE_1500 1500
#define TEST_SCORE_2000 2000
#define TEST_SCORE_5000 5000
#define TEST_SCORE_9000 9000
#define TEST_SCORE_10000 10000
#define TEST_SCORE_10500 10500
#define TEST_SCORE_11000 11000
#define TEST_SCORE_12000 12000

#define TEST_PLAYER_INDEX_0 0
#define TEST_PLAYER_INDEX_1 1
#define TEST_PLAYER_INDEX_7 7
#define TEST_PLAYER_INVALID -1
#define TEST_SHOW_COUNT_ZERO 0
#define TEST_SHOW_COUNT_ONE 1
#define TEST_SHOW_COUNT_TWO 2
#define TEST_SHOW_COUNT_THREE 3
#define TEST_SHOW_COUNT_FOUR 4
#define TEST_BLINK_ADVANCE_100MS 100
#define TEST_BLINK_ADVANCE_50MS 50
#define TEST_BLINK_ADVANCE_450MS 450

// Expected Packed Mock NeoPixel Colors (ColorHSV packs: (hue << 16) | (sat << 8) | val)
#define MOCK_SATURATION_FULL 255u
#define MOCK_BRIGHTNESS_SOLID 128u
#define MOCK_BRIGHTNESS_HALF_REMAINDER 25u // 4th-degree polynomial y(0.5) = 0.2 -> (int)(128 * 0.2) = 25
#define MOCK_BRIGHTNESS_ZERO 0u
#define EXPECTED_COLOR_FULL (((uint32_t)TEST_HUE << 16) | (MOCK_SATURATION_FULL << 8) | MOCK_BRIGHTNESS_SOLID)
#define EXPECTED_COLOR_HALF_REMAINDER (((uint32_t)TEST_HUE << 16) | (MOCK_SATURATION_FULL << 8) | MOCK_BRIGHTNESS_HALF_REMAINDER)
#define EXPECTED_COLOR_ZERO_REMAINDER (((uint32_t)TEST_HUE << 16) | (MOCK_SATURATION_FULL << 8) | MOCK_BRIGHTNESS_ZERO)

// Access global mock state
extern std::map<uint16_t, uint32_t> mockNeoPixelState;
extern int mockNeoPixelShowCount;

LedProgressGrid* grid;

void setUp(void) {
    mockNeoPixelState.clear();
    mockNeoPixelShowCount = TEST_SHOW_COUNT_ZERO;
    grid = new LedProgressGrid(TEST_NEOPIXEL_PIN);
    grid->begin();
}

void tearDown(void) {
    delete grid;
}

// Verifies that begin() (via reset()) leaves all NeoPixels cleared initially.
void test_LedProgressGrid_InitialState(void) {
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ZERO, mockNeoPixelState.size());
}

// Verifies that adding players returns sequential 0-based player indices.
void test_LedProgressGrid_AddPlayer(void) {
    int p1 = grid->addPlayer(TEST_HUE);
    int p2 = grid->addPlayer(TEST_HUE);

    TEST_ASSERT_EQUAL(TEST_PLAYER_INDEX_0, p1);
    TEST_ASSERT_EQUAL(TEST_PLAYER_INDEX_1, p2);
}

// Verifies that repeated update() calls with identical state skip redundant show() calls.
void test_LedProgressGrid_Optimization(void) {
    std::vector<int> scores = {TEST_SCORE_1000, TEST_SCORE_2000};
    grid->addPlayer(TEST_HUE);
    grid->addPlayer(TEST_HUE);

    mockNeoPixelShowCount = TEST_SHOW_COUNT_ZERO;
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    int count1 = mockNeoPixelShowCount;
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ONE, count1);

    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    int count2 = mockNeoPixelShowCount;
    TEST_ASSERT_EQUAL(count1, count2);

    // Changing state should trigger show()
    scores[TEST_PLAYER_INDEX_0] = TEST_SCORE_1100;
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    TEST_ASSERT_EQUAL(count1 + TEST_SHOW_COUNT_ONE, mockNeoPixelShowCount);
}

// Verifies that pregame blinking only triggers hardware refreshes when the 500ms blink phase flips.
void test_LedProgressGrid_Pregame_Blink_Optimization(void) {
    grid->reset();
    mockNeoPixelShowCount = TEST_SHOW_COUNT_ZERO;

    // Force 100ms (< 500ms blink threshold)
    advance_millis(TEST_BLINK_ADVANCE_100MS);
    grid->displayPlayersPregame(TEST_HUE);
    int count1 = mockNeoPixelShowCount;
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ONE, count1);

    // Call again at same time
    grid->displayPlayersPregame(TEST_HUE);
    TEST_ASSERT_EQUAL(count1, mockNeoPixelShowCount);

    // Advance 50ms (still < 500ms, so blink state unchanged)
    advance_millis(TEST_BLINK_ADVANCE_50MS);
    grid->displayPlayersPregame(TEST_HUE);
    TEST_ASSERT_EQUAL(count1, mockNeoPixelShowCount);

    // Advance to 600ms (blink state changes)
    advance_millis(TEST_BLINK_ADVANCE_450MS);
    grid->displayPlayersPregame(TEST_HUE);
    TEST_ASSERT_EQUAL(count1 + TEST_SHOW_COUNT_ONE, mockNeoPixelShowCount);
}

// Verifies that 50% progress (5,000 / 10,000) fills exactly 5 of 10 columns across single-player rows (2-5) in serpentine order.
void test_LedProgressGrid_Update_Basic(void) {
    grid->addPlayer(TEST_HUE);
    std::vector<int> scores = {TEST_SCORE_5000};
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);

    // 1 player occupies rows 2, 3, 4, 5. 5000 / 10000 = 0.5 -> 5 solid pixels (cols 0..4) + 0-remainder pixel at col 5.
    for (int col = COL_0; col <= COL_4; ++col) {
        TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_2, col)]);
        TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_3, col)]);
    }
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_ZERO_REMAINDER, mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_2, COL_5)]);
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_ZERO_REMAINDER, mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_3, COL_5)]);
    TEST_ASSERT_EQUAL(PIXEL_NOT_SET, mockNeoPixelState.count(LedProgressGrid::get_pixel_index(ROW_2, COL_6)));
    TEST_ASSERT_EQUAL(PIXEL_NOT_SET, mockNeoPixelState.count(LedProgressGrid::get_pixel_index(ROW_3, COL_6)));
}

// Verifies that update() safely exits early without calling show() if fewer scores than registered players are passed.
void test_LedProgressGrid_InsufficientScores(void) {
    grid->addPlayer(TEST_HUE);
    std::vector<int> emptyScores;

    mockNeoPixelShowCount = TEST_SHOW_COUNT_ZERO;
    grid->update(emptyScores.data(), emptyScores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);

    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ZERO, mockNeoPixelShowCount);
}

// Verifies that player registration enforces the 8-row MAX_PLAYERS hardware limit.
void test_LedProgressGrid_MaxPlayers(void) {
    for (int i = TEST_PLAYER_INDEX_0; i < MAX_PLAYERS; ++i) {
        int idx = grid->addPlayer(TEST_HUE);
        TEST_ASSERT_EQUAL(i, idx);

        if (i < MAX_PLAYERS - 1) {
            TEST_ASSERT_FALSE(grid->isMaxPlayersReached());
        }
    }

    TEST_ASSERT_TRUE(grid->isMaxPlayersReached());

    // Attempting to add a 9th player must fail
    int idx = grid->addPlayer(TEST_HUE);
    TEST_ASSERT_EQUAL(TEST_PLAYER_INVALID, idx);
    TEST_ASSERT_TRUE(grid->isMaxPlayersReached());
}

// Verifies that lowering target score invalidates cached state and expands 1,000 pts from 1 column to all 10 columns.
void test_LedProgressGrid_SetTargetScore(void) {
    mockNeoPixelShowCount = TEST_SHOW_COUNT_ZERO;
    grid->addPlayer(TEST_HUE);
    std::vector<int> scores = {TEST_SCORE_1000};

    // Default target is 10000: 1000/10000 = 0.1 -> 1 full column out of 10
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    int showCount1 = mockNeoPixelShowCount;
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ONE, showCount1);
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_2, COL_0)]);
    TEST_ASSERT_EQUAL(PIXEL_NOT_SET, mockNeoPixelState.count(LedProgressGrid::get_pixel_index(ROW_2, COL_9)));

    // Lower target to 1000: 1000/1000 = 1.0 -> all 10 columns filled
    grid->setTargetScore(TEST_TARGET_SCORE_LOW);
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);

    TEST_ASSERT_EQUAL(showCount1 + TEST_SHOW_COUNT_ONE, mockNeoPixelShowCount);
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_2, COL_9)]);
}

// Verifies that _maxScore scales exactly to the highest score (above target) rather than rounding to fixed steps.
void test_LedProgressGrid_MaxScore_Exact(void) {
    grid->setTargetScore(TEST_TARGET_SCORE_DEFAULT);
    grid->addPlayer(TEST_HUE);
    std::vector<int> scores = {TEST_SCORE_11000};

    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    TEST_ASSERT_EQUAL(TEST_SCORE_11000, grid->getMaxScore());
}

// Verifies that _maxScore dynamically incorporates the active player's blinking at-risk score.
void test_LedProgressGrid_MaxScore_IncludesAtRisk(void) {
    grid->setTargetScore(TEST_TARGET_SCORE_DEFAULT);
    grid->addPlayer(TEST_HUE);
    std::vector<int> scores = {TEST_SCORE_9000};

    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_1500);
    TEST_ASSERT_EQUAL(TEST_SCORE_10500, grid->getMaxScore());
}

// Verifies that _maxScore shrinks back to targetScore when an at-risk score above target is cleared (e.g. Farkle).
void test_LedProgressGrid_MaxScore_Shrinking(void) {
    grid->setTargetScore(TEST_TARGET_SCORE_DEFAULT);
    grid->addPlayer(TEST_HUE);
    std::vector<int> scores = {TEST_SCORE_12000};

    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    TEST_ASSERT_EQUAL(TEST_SCORE_12000, grid->getMaxScore());

    scores[TEST_PLAYER_INDEX_0] = TEST_SCORE_10000;
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_2000);
    TEST_ASSERT_EQUAL(TEST_SCORE_12000, grid->getMaxScore());

    // Farkle clears blinkingScore; _maxScore shrinks back to targetScore (10000)
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    TEST_ASSERT_EQUAL(TEST_TARGET_SCORE_DEFAULT, grid->getMaxScore());
}

// Verifies 8x10 grid dimensions and serpentine pixel index mapping on even (R-to-L) and odd (L-to-R) rows matching the PCB schematic.
void test_LedProgressGrid_SerpentinePixelIndex(void) {
    TEST_ASSERT_EQUAL(EXPECTED_GRID_ROWS, GRID_ROWS);
    TEST_ASSERT_EQUAL(EXPECTED_GRID_COLS, GRID_COLS);
    TEST_ASSERT_EQUAL(EXPECTED_GRID_NUM_PIXELS, GRID_NUM_PIXELS);

    // Even rows (0, 2, 4, 6) flow Right-to-Left: Col 9 -> first pixel, Col 0 -> last pixel in row
    TEST_ASSERT_EQUAL(PIXEL_INDEX_R0_C9, LedProgressGrid::get_pixel_index(ROW_0, COL_9));
    TEST_ASSERT_EQUAL(PIXEL_INDEX_R0_C0, LedProgressGrid::get_pixel_index(ROW_0, COL_0));
    TEST_ASSERT_EQUAL(PIXEL_INDEX_R2_C9, LedProgressGrid::get_pixel_index(ROW_2, COL_9));
    TEST_ASSERT_EQUAL(PIXEL_INDEX_R2_C0, LedProgressGrid::get_pixel_index(ROW_2, COL_0));

    // Odd rows (1, 3, 5, 7) flow Left-to-Right: Col 0 -> first pixel, Col 9 -> last pixel in row
    TEST_ASSERT_EQUAL(PIXEL_INDEX_R1_C0, LedProgressGrid::get_pixel_index(ROW_1, COL_0));
    TEST_ASSERT_EQUAL(PIXEL_INDEX_R1_C9, LedProgressGrid::get_pixel_index(ROW_1, COL_9));
    TEST_ASSERT_EQUAL(PIXEL_INDEX_R7_C0, LedProgressGrid::get_pixel_index(ROW_7, COL_0));
    TEST_ASSERT_EQUAL(PIXEL_INDEX_R7_C9, LedProgressGrid::get_pixel_index(ROW_7, COL_9));
}

// Verifies 10-column progress fill and partial-pixel gamma brightness at 500, 1000, 1500, and 10000 pts across all 80 pixels.
void test_LedProgressGrid_TenColumnProgressFill(void) {
    grid->setTargetScore(TEST_TARGET_SCORE_DEFAULT);
    for (int i = TEST_PLAYER_INDEX_0; i < MAX_PLAYERS; ++i) {
        grid->addPlayer(TEST_HUE);
    }

    // Case 1: 500 pts on Row 0 (even) -> 0.5 column -> col 0 (pixel 9) partial brightness, col 1 (pixel 8) untouched
    //         1500 pts on Row 1 (odd) -> 1.5 columns -> col 0 (pixel 10) full, col 1 (pixel 11) partial, col 2 (pixel 12) untouched
    //         10000 pts on Row 7 (odd) -> 10 full columns -> pixels 70..79 all full, proving 80-pixel addressing works
    std::vector<int> scores(MAX_PLAYERS, TEST_SCORE_ZERO);
    scores[TEST_PLAYER_INDEX_0] = TEST_SCORE_500;
    scores[TEST_PLAYER_INDEX_1] = TEST_SCORE_1500;
    scores[TEST_PLAYER_INDEX_7] = TEST_SCORE_10000;

    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);

    // Row 0 (500 pts = 0.5 cols)
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_HALF_REMAINDER, mockNeoPixelState[PIXEL_INDEX_R0_C0]);
    TEST_ASSERT_EQUAL(PIXEL_NOT_SET, mockNeoPixelState.count(PIXEL_INDEX_R0_C1));

    // Row 1 (1500 pts = 1.5 cols)
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockNeoPixelState[PIXEL_INDEX_R1_C0]);
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_HALF_REMAINDER, mockNeoPixelState[PIXEL_INDEX_R1_C1]);
    TEST_ASSERT_EQUAL(PIXEL_NOT_SET, mockNeoPixelState.count(PIXEL_INDEX_R1_C2));

    // Row 7 (10000 pts = 10 full cols, pixels 70..79, no out-of-bounds write at pixel 80)
    for (int col = COL_0; col <= COL_9; ++col) {
        int pixelIdx = LedProgressGrid::get_pixel_index(ROW_7, col);
        TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockNeoPixelState[pixelIdx]);
    }
    TEST_ASSERT_EQUAL(PIXEL_NOT_SET, mockNeoPixelState.count(PIXEL_INDEX_OUT_OF_BOUNDS));

    // Case 2: 1000 pts on Row 0 (even) -> exactly 1 full column -> col 0 (pixel 9) full, col 1 (pixel 8) zero remainder
    scores[TEST_PLAYER_INDEX_0] = TEST_SCORE_1000;
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);

    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockNeoPixelState[PIXEL_INDEX_R0_C0]);
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_ZERO_REMAINDER, mockNeoPixelState[PIXEL_INDEX_R0_C1]);
    TEST_ASSERT_EQUAL(PIXEL_NOT_SET, mockNeoPixelState.count(PIXEL_INDEX_R0_C2));
}

#define TEST_BRIGHTNESS_SCALE_FULL 1.0f
#define TEST_BRIGHTNESS_SCALE_HALF 0.5f
#define TEST_BRIGHTNESS_SCALE_TINY 0.001f
#define TEST_BRIGHTNESS_SCALE_ZERO 0.0f
#define TEST_BRIGHTNESS_SCALE_NEGATIVE -0.25f
#define TEST_BRIGHTNESS_SCALE_OVER 1.75f
#define MOCK_BRIGHTNESS_HALF 64u        // round(128 * 0.5) = 64
#define MOCK_BRIGHTNESS_MIN_CLAMPED 1u  // non-zero scaled pixel clamped >= 1
#define MOCK_HUE_STEP_8_ROWS (65536u / 8u)
#define PREVIEW_ROW_RED 0
#define PREVIEW_ROW_CYAN 4
#define PREVIEW_HUE_RED 0u
#define PREVIEW_HUE_CYAN 32768u
#define PREVIEW_BRIGHTNESS_CYAN_HALF 43u // round(128 * 0.5 / 1.5) = 43
#define EXPECTED_COLOR_SCALED_HALF (((uint32_t)TEST_HUE << 16) | (MOCK_SATURATION_FULL << 8) | MOCK_BRIGHTNESS_HALF)
#define EXPECTED_COLOR_SCALED_MIN (((uint32_t)TEST_HUE << 16) | (MOCK_SATURATION_FULL << 8) | MOCK_BRIGHTNESS_MIN_CLAMPED)
#define EXPECTED_COLOR_SCALED_ZERO (((uint32_t)TEST_HUE << 16) | (MOCK_SATURATION_FULL << 8) | MOCK_BRIGHTNESS_ZERO)

static uint32_t packMockColor(uint16_t hue, uint8_t brightness) {
    return (static_cast<uint32_t>(hue) << 16) | (MOCK_SATURATION_FULL << 8) | brightness;
}

static uint32_t packCompensatedMockColor(uint16_t hue, uint8_t baseBrightness, float scale) {
    uint8_t compensated = scaleBrightnessByte(baseBrightness, scale * LedProgressGrid::getHueBrightnessFactor(hue));
    return packMockColor(hue, compensated);
}

// Verifies setBrightnessScale() scales pixel brightness proportionally (clamped >= 1 for positive scales,
// 0 for <= 0.0f, 1.0f for > 1.0f), short-circuits unchanged scales, scales displayPlayersPregame(),
// and displayBrightnessPreview() fills all 80 pixels across 8 saturated row hues and re-renders after clear().
void test_LedProgressGrid_BrightnessScale_AndPreview(void) {
    grid->addPlayer(TEST_HUE);
    std::vector<int> scores = {TEST_SCORE_5000};
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_2, COL_0)]);

    // Scale to 0.5 -> forces refresh and halves solid brightness to 64
    mockNeoPixelShowCount = TEST_SHOW_COUNT_ZERO;
    grid->setBrightnessScale(TEST_BRIGHTNESS_SCALE_HALF);
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ONE, mockNeoPixelShowCount);
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_SCALED_HALF, mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_2, COL_0)]);

    // Re-applying identical scale short-circuits and does not invalidate cache
    mockNeoPixelShowCount = TEST_SHOW_COUNT_ZERO;
    grid->setBrightnessScale(TEST_BRIGHTNESS_SCALE_HALF);
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ZERO, mockNeoPixelShowCount);

    // Tiny positive scale clamps non-zero brightness to at least 1
    grid->setBrightnessScale(TEST_BRIGHTNESS_SCALE_TINY);
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_SCALED_MIN, mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_2, COL_0)]);

    // Zero and negative scales clamp to 0 (off)
    grid->setBrightnessScale(TEST_BRIGHTNESS_SCALE_ZERO);
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_SCALED_ZERO, mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_2, COL_0)]);

    mockNeoPixelShowCount = TEST_SHOW_COUNT_ZERO;
    grid->setBrightnessScale(TEST_BRIGHTNESS_SCALE_NEGATIVE);
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ZERO, mockNeoPixelShowCount); // Already clamped at 0.0f

    // Scale above 1.0 clamps to full brightness (128)
    grid->setBrightnessScale(TEST_BRIGHTNESS_SCALE_OVER);
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_2, COL_0)]);

    // displayPlayersPregame() respects scaled brightness
    grid->setBrightnessScale(TEST_BRIGHTNESS_SCALE_HALF);
    grid->displayPlayersPregame(std::nullopt);
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_SCALED_HALF, mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_2, COL_0)]);

    // Brightness preview fills all 8 rows x 10 cols with 8 distinct saturated hues at compensated scaled brightness
    mockNeoPixelState.clear();
    mockNeoPixelShowCount = TEST_SHOW_COUNT_ZERO;
    grid->displayBrightnessPreview();
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ONE, mockNeoPixelShowCount);

    // Direct non-tautological check: Red (row 0, primary -> 64) vs Cyan (row 4, mixed -> 43) at 0.5x
    TEST_ASSERT_EQUAL_UINT32(packMockColor(PREVIEW_HUE_RED, MOCK_BRIGHTNESS_HALF),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(PREVIEW_ROW_RED, COL_0)]);
    TEST_ASSERT_EQUAL_UINT32(packMockColor(PREVIEW_HUE_CYAN, PREVIEW_BRIGHTNESS_CYAN_HALF),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(PREVIEW_ROW_CYAN, COL_0)]);

    for (int row = ROW_0; row < EXPECTED_GRID_ROWS; ++row) {
        uint16_t expectedRowHue = static_cast<uint16_t>(row * MOCK_HUE_STEP_8_ROWS);
        uint32_t expectedColor = packCompensatedMockColor(expectedRowHue, MOCK_BRIGHTNESS_SOLID, TEST_BRIGHTNESS_SCALE_HALF);
        for (int col = COL_0; col < EXPECTED_GRID_COLS; ++col) {
            TEST_ASSERT_EQUAL_UINT32(expectedColor, mockNeoPixelState[LedProgressGrid::get_pixel_index(row, col)]);
        }
    }
    TEST_ASSERT_EQUAL(EXPECTED_GRID_NUM_PIXELS, (int)mockNeoPixelState.size());

    // Repeated call with unchanged scale skips redundant hardware refresh
    grid->displayBrightnessPreview();
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ONE, mockNeoPixelShowCount);

    // clear() invalidates preview cache so a subsequent displayBrightnessPreview() re-renders
    grid->clear();
    mockNeoPixelShowCount = TEST_SHOW_COUNT_ZERO;
    grid->displayBrightnessPreview();
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ONE, mockNeoPixelShowCount);
}

#define COLOR_WHEEL_TEST_DIM_BRIGHTNESS 38u
#define COLOR_WHEEL_TEST_CURSOR_COARSE 5
#define COLOR_WHEEL_TEST_CURSOR_COARSE_NEXT 6
#define COLOR_WHEEL_TEST_CURSOR_FINE 10
#define COLOR_WHEEL_TEST_CURSOR_FINE_NEXT 11
#define COLOR_WHEEL_TEST_FINE_CURSOR_COL 7
#define COLOR_WHEEL_TEST_COARSE_IDX_0 0u
#define COLOR_WHEEL_TEST_COARSE_IDX_10 10u
#define COLOR_WHEEL_TEST_COARSE_IDX_16 16u
#define COLOR_WHEEL_TEST_COARSE_IDX_17 17u
#define COLOR_WHEEL_TEST_COARSE_IDX_25 25u
#define COLOR_WHEEL_TEST_COARSE_IDX_31 31u
#define COLOR_WHEEL_TEST_BASE_HUE_ZERO 0u
#define COLOR_WHEEL_TEST_BASE_HUE_OFFSET 12345u
#define COLOR_WHEEL_TEST_BASE_HUE_OFFSET_ALT 23456u
#define COLOR_WHEEL_TEST_CENTER_HUE 16384u
#define COLOR_WHEEL_TEST_CENTER_HUE_ALT 32768u
#define COLOR_WHEEL_TEST_CENTER_HUE_ZERO 0u
#define COLOR_WHEEL_TEST_CENTER_HUE_HIGH 65000u
#define COLOR_WHEEL_TEST_WRAPPED_ARCH_START_HUE (HUE_MAX_16BIT - (COLOR_WHEEL_FINE_MIDPOINT * COLOR_WHEEL_FINE_HUE_STEP))
#define COLOR_WHEEL_TEST_WRAPPED_ARCH_END_HUE 1256u // (65000 + 7 * 256) % 65536 = 1256
#define COLOR_WHEEL_TEST_BLINK_ON_MS 600
#define COLOR_WHEEL_TEST_BLINK_OFF_MS 500
#define COLOR_WHEEL_TEST_BLINK_PERIOD_MS (2 * COLOR_WHEEL_TEST_BLINK_OFF_MS)
#define COLOR_WHEEL_SWATCH_ROW_START 1
#define COLOR_WHEEL_SWATCH_ROW_END 6
#define COLOR_WHEEL_SWATCH_COL_START 1
#define COLOR_WHEEL_SWATCH_COL_END 8
#define COLOR_WHEEL_SWATCH_PIXEL_COUNT ((COLOR_WHEEL_SWATCH_ROW_END - COLOR_WHEEL_SWATCH_ROW_START + 1) * (COLOR_WHEEL_SWATCH_COL_END - COLOR_WHEEL_SWATCH_COL_START + 1))
#define COLOR_WHEEL_FINE_LAST_INDEX (COLOR_WHEEL_FINE_STEPS - 1)
#define COLOR_WHEEL_COARSE_LAST_INDEX (COLOR_WHEEL_COARSE_STEPS - 1)
#define COLOR_WHEEL_FINE_ARCH_EXPECTED_LIT_BLINK_ON (COLOR_WHEEL_FINE_STEPS + COLOR_WHEEL_SWATCH_PIXEL_COUNT)
#define COLOR_WHEEL_FINE_ARCH_EXPECTED_LIT_BLINK_OFF (COLOR_WHEEL_FINE_LAST_INDEX + COLOR_WHEEL_SWATCH_PIXEL_COUNT)
#define COLOR_WHEEL_BOTTOM_PERIM_ROW_START 4
#define COLOR_WHEEL_COL_8 8
#define COLOR_WHEEL_TEST_CURSOR_NEGATIVE -5
#define COLOR_WHEEL_TEST_CURSOR_OVER_COARSE 40
#define COLOR_WHEEL_TEST_CURSOR_OVER_FINE 25
#define COLOR_WHEEL_TEST_SHARED_CURSOR 5

static void alignMillisToBlinkOn() {
    unsigned long currentMod = millis() % COLOR_WHEEL_TEST_BLINK_PERIOD_MS;
    if (currentMod <= COLOR_WHEEL_TEST_BLINK_OFF_MS) {
        advance_millis(COLOR_WHEEL_TEST_BLINK_ON_MS - currentMod);
    }
}

static void assertBottomPerimeterState(int expectedCount) {
    for (int row = COLOR_WHEEL_BOTTOM_PERIM_ROW_START; row < EXPECTED_GRID_ROWS; ++row) {
        TEST_ASSERT_EQUAL(expectedCount, mockNeoPixelState.count(LedProgressGrid::get_pixel_index(row, COL_0)));
        TEST_ASSERT_EQUAL(expectedCount, mockNeoPixelState.count(LedProgressGrid::get_pixel_index(row, COL_9)));
    }
    for (int col = COLOR_WHEEL_SWATCH_COL_START; col <= COLOR_WHEEL_COL_8; ++col) {
        TEST_ASSERT_EQUAL(expectedCount, mockNeoPixelState.count(LedProgressGrid::get_pixel_index(ROW_7, col)));
    }
}

// Verifies displayColorWheelCoarse() anchors pixel (0,0) at an arbitrary non-aligned baseHue
// (12345), illuminates all 32 perimeter pixels in clockwise order at (baseHue + idx * 2048) % 65536
// with dimmed palette brightness (including bottom-right corner and bottom edge), blinks the cursor
// pixel on the 500ms timer, lights the 6x8 inner swatch solid in the selected hue at scaled
// brightness, and caches state while invalidating on cursor or baseHue-only changes.
void test_LedProgressGrid_ColorWheelCoarse(void) {
    alignMillisToBlinkOn();

    mockNeoPixelShowCount = TEST_SHOW_COUNT_ZERO;
    grid->displayColorWheelCoarse(COLOR_WHEEL_TEST_BASE_HUE_OFFSET, COLOR_WHEEL_TEST_CURSOR_COARSE);
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ONE, mockNeoPixelShowCount);

    // Cursor at index 5 is (row 0, col 5) with hue (baseHue + 5 * 2048) % 65536 at full brightness (blink ON)
    uint16_t cursorHue = colorWheelCoarseHue(COLOR_WHEEL_TEST_BASE_HUE_OFFSET, COLOR_WHEEL_TEST_CURSOR_COARSE);
    uint32_t expectedCursorOn = packCompensatedMockColor(cursorHue, MOCK_BRIGHTNESS_SOLID, TEST_BRIGHTNESS_SCALE_FULL);
    TEST_ASSERT_EQUAL_UINT32(expectedCursorOn, mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_0, COL_5)]);

    // Unselected perimeter pixels across all 4 edges anchored on baseHue (12345):
    // idx 0 -> (0,0), idx 10 -> (1,9), idx 16 -> (7,9) bottom-right corner,
    // idx 17 -> (7,8) bottom edge, idx 25 -> (7,0) bottom-left corner, idx 31 -> (1,0)
    TEST_ASSERT_EQUAL_UINT32(packCompensatedMockColor(COLOR_WHEEL_TEST_BASE_HUE_OFFSET, COLOR_WHEEL_TEST_DIM_BRIGHTNESS, TEST_BRIGHTNESS_SCALE_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_0, COL_0)]);
    TEST_ASSERT_EQUAL_UINT32(packCompensatedMockColor(colorWheelCoarseHue(COLOR_WHEEL_TEST_BASE_HUE_OFFSET, COLOR_WHEEL_TEST_COARSE_IDX_10), COLOR_WHEEL_TEST_DIM_BRIGHTNESS, TEST_BRIGHTNESS_SCALE_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_1, COL_9)]);
    TEST_ASSERT_EQUAL_UINT32(packCompensatedMockColor(colorWheelCoarseHue(COLOR_WHEEL_TEST_BASE_HUE_OFFSET, COLOR_WHEEL_TEST_COARSE_IDX_16), COLOR_WHEEL_TEST_DIM_BRIGHTNESS, TEST_BRIGHTNESS_SCALE_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_7, COL_9)]);
    TEST_ASSERT_EQUAL_UINT32(packCompensatedMockColor(colorWheelCoarseHue(COLOR_WHEEL_TEST_BASE_HUE_OFFSET, COLOR_WHEEL_TEST_COARSE_IDX_17), COLOR_WHEEL_TEST_DIM_BRIGHTNESS, TEST_BRIGHTNESS_SCALE_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_7, COLOR_WHEEL_COL_8)]);
    TEST_ASSERT_EQUAL_UINT32(packCompensatedMockColor(colorWheelCoarseHue(COLOR_WHEEL_TEST_BASE_HUE_OFFSET, COLOR_WHEEL_TEST_COARSE_IDX_25), COLOR_WHEEL_TEST_DIM_BRIGHTNESS, TEST_BRIGHTNESS_SCALE_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_7, COL_0)]);
    TEST_ASSERT_EQUAL_UINT32(packCompensatedMockColor(colorWheelCoarseHue(COLOR_WHEEL_TEST_BASE_HUE_OFFSET, COLOR_WHEEL_TEST_COARSE_IDX_31), COLOR_WHEEL_TEST_DIM_BRIGHTNESS, TEST_BRIGHTNESS_SCALE_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_1, COL_0)]);

    // Inner 6x8 swatch (rows 1..6, cols 1..8) solid in selected hue at full brightness
    for (int row = COLOR_WHEEL_SWATCH_ROW_START; row <= COLOR_WHEEL_SWATCH_ROW_END; ++row) {
        for (int col = COLOR_WHEEL_SWATCH_COL_START; col <= COLOR_WHEEL_SWATCH_COL_END; ++col) {
            TEST_ASSERT_EQUAL_UINT32(expectedCursorOn, mockNeoPixelState[LedProgressGrid::get_pixel_index(row, col)]);
        }
    }
    TEST_ASSERT_EQUAL(EXPECTED_GRID_NUM_PIXELS, (int)mockNeoPixelState.size());

    // Repeated call with same baseHue, cursor & blink phase skips show()
    grid->displayColorWheelCoarse(COLOR_WHEEL_TEST_BASE_HUE_OFFSET, COLOR_WHEEL_TEST_CURSOR_COARSE);
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ONE, mockNeoPixelShowCount);

    // Advance 500ms so blink flips OFF -> triggers refresh and turns cursor pixel OFF while swatch stays lit
    advance_millis(COLOR_WHEEL_TEST_BLINK_OFF_MS);
    grid->displayColorWheelCoarse(COLOR_WHEEL_TEST_BASE_HUE_OFFSET, COLOR_WHEEL_TEST_CURSOR_COARSE);
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_TWO, mockNeoPixelShowCount);
    TEST_ASSERT_EQUAL(PIXEL_NOT_SET, mockNeoPixelState.count(LedProgressGrid::get_pixel_index(ROW_0, COL_5)));
    TEST_ASSERT_EQUAL_UINT32(expectedCursorOn, mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_1, COL_4)]);

    // Changing cursor triggers refresh
    grid->displayColorWheelCoarse(COLOR_WHEEL_TEST_BASE_HUE_OFFSET, COLOR_WHEEL_TEST_CURSOR_COARSE_NEXT);
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_THREE, mockNeoPixelShowCount);

    // Changing baseHue alone with identical cursorIndex and blink phase invalidates cache
    grid->displayColorWheelCoarse(COLOR_WHEEL_TEST_BASE_HUE_OFFSET_ALT, COLOR_WHEEL_TEST_CURSOR_COARSE_NEXT);
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_FOUR, mockNeoPixelShowCount);
}

// Verifies displayColorWheelFine() illuminates only the 16-LED top-half open arch, keeps the
// bottom perimeter completely OFF, blinks the cursor pixel, lights the 6x8 inner swatch in the
// fine-tuned hue, respects _brightnessScale, caches state, and invalidates cache on centerHue-only
// and cursorIndex-only changes.
void test_LedProgressGrid_ColorWheelFine(void) {
    grid->setBrightnessScale(TEST_BRIGHTNESS_SCALE_HALF);
    alignMillisToBlinkOn();

    mockNeoPixelShowCount = TEST_SHOW_COUNT_ZERO;
    grid->displayColorWheelFine(COLOR_WHEEL_TEST_CENTER_HUE, COLOR_WHEEL_TEST_CURSOR_FINE);
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ONE, mockNeoPixelShowCount);

    // Repeated identical call skips show()
    grid->displayColorWheelFine(COLOR_WHEEL_TEST_CENTER_HUE, COLOR_WHEEL_TEST_CURSOR_FINE);
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ONE, mockNeoPixelShowCount);

    // Arch index 10 corresponds to top edge col 7 -> (0, 7), hue = centerHue + (10 - 8) * 256
    uint16_t expectedFineHue = static_cast<uint16_t>(COLOR_WHEEL_TEST_CENTER_HUE + ((COLOR_WHEEL_TEST_CURSOR_FINE - COLOR_WHEEL_FINE_MIDPOINT) * COLOR_WHEEL_FINE_HUE_STEP));
    uint32_t expectedSelectedColor = packCompensatedMockColor(expectedFineHue, MOCK_BRIGHTNESS_SOLID, TEST_BRIGHTNESS_SCALE_HALF);
    TEST_ASSERT_EQUAL_UINT32(expectedSelectedColor, mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_0, COLOR_WHEEL_TEST_FINE_CURSOR_COL)]);

    // Arch start index 0 -> (3, 0), hue = centerHue - 8 * 256, compensated dimmed half brightness
    uint16_t expectedArchStartHue = static_cast<uint16_t>(COLOR_WHEEL_TEST_CENTER_HUE - (COLOR_WHEEL_FINE_MIDPOINT * COLOR_WHEEL_FINE_HUE_STEP));
    TEST_ASSERT_EQUAL_UINT32(packCompensatedMockColor(expectedArchStartHue, COLOR_WHEEL_TEST_DIM_BRIGHTNESS, TEST_BRIGHTNESS_SCALE_HALF),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_3, COL_0)]);

    // Arch end index 15 -> (3, 9), hue = centerHue + 7 * 256, compensated dimmed half brightness
    uint16_t expectedArchEndHue = static_cast<uint16_t>(COLOR_WHEEL_TEST_CENTER_HUE + ((COLOR_WHEEL_FINE_LAST_INDEX - COLOR_WHEEL_FINE_MIDPOINT) * COLOR_WHEEL_FINE_HUE_STEP));
    TEST_ASSERT_EQUAL_UINT32(packCompensatedMockColor(expectedArchEndHue, COLOR_WHEEL_TEST_DIM_BRIGHTNESS, TEST_BRIGHTNESS_SCALE_HALF),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_3, COL_9)]);

    // Inner 6x8 swatch solid in fine-tuned hue at compensated scaled brightness (52)
    for (int row = COLOR_WHEEL_SWATCH_ROW_START; row <= COLOR_WHEEL_SWATCH_ROW_END; ++row) {
        for (int col = COLOR_WHEEL_SWATCH_COL_START; col <= COLOR_WHEEL_SWATCH_COL_END; ++col) {
            TEST_ASSERT_EQUAL_UINT32(expectedSelectedColor, mockNeoPixelState[LedProgressGrid::get_pixel_index(row, col)]);
        }
    }

    // Bottom perimeter completely OFF: (4..7, 0), (4..7, 9), and (7, 1..8)
    assertBottomPerimeterState(PIXEL_NOT_SET);

    TEST_ASSERT_EQUAL(COLOR_WHEEL_FINE_ARCH_EXPECTED_LIT_BLINK_ON, (int)mockNeoPixelState.size());

    // Changing centerHue alone with identical cursorIndex invalidates cache and triggers show()
    grid->displayColorWheelFine(COLOR_WHEEL_TEST_CENTER_HUE_ALT, COLOR_WHEEL_TEST_CURSOR_FINE);
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_TWO, mockNeoPixelShowCount);

    // Flip blink OFF -> cursor pixel turns OFF
    advance_millis(COLOR_WHEEL_TEST_BLINK_OFF_MS);
    grid->displayColorWheelFine(COLOR_WHEEL_TEST_CENTER_HUE_ALT, COLOR_WHEEL_TEST_CURSOR_FINE);
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_THREE, mockNeoPixelShowCount);
    TEST_ASSERT_EQUAL(PIXEL_NOT_SET, mockNeoPixelState.count(LedProgressGrid::get_pixel_index(ROW_0, COLOR_WHEEL_TEST_FINE_CURSOR_COL)));
    TEST_ASSERT_EQUAL(COLOR_WHEEL_FINE_ARCH_EXPECTED_LIT_BLINK_OFF, (int)mockNeoPixelState.size());

    // Changing cursorIndex alone with identical centerHue and blink state invalidates cache
    grid->displayColorWheelFine(COLOR_WHEEL_TEST_CENTER_HUE_ALT, COLOR_WHEEL_TEST_CURSOR_FINE_NEXT);
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_FOUR, mockNeoPixelShowCount);
}

// Verifies color wheel edge cases: lower and upper fine hue wraparound (centerHue=0 -> 63488,
// centerHue=65000 -> 1256), out-of-bounds cursorIndex clamping for both coarse and fine modes,
// and bidirectional Coarse <-> Fine mode switches with the same cursorIndex clearing and
// re-illuminating all 16 bottom perimeter pixels.
void test_LedProgressGrid_ColorWheelEdgeCases(void) {
    alignMillisToBlinkOn();

    // 1. Hue wraparound at centerHue = 0 (lower) and centerHue = 65000 (upper)
    grid->displayColorWheelFine(COLOR_WHEEL_TEST_CENTER_HUE_ZERO, COLOR_WHEEL_FINE_MIDPOINT);
    TEST_ASSERT_EQUAL_UINT32(packCompensatedMockColor(COLOR_WHEEL_TEST_WRAPPED_ARCH_START_HUE, COLOR_WHEEL_TEST_DIM_BRIGHTNESS, TEST_BRIGHTNESS_SCALE_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_3, COL_0)]);

    grid->displayColorWheelFine(COLOR_WHEEL_TEST_CENTER_HUE_HIGH, COLOR_WHEEL_FINE_MIDPOINT);
    TEST_ASSERT_EQUAL_UINT32(packCompensatedMockColor(COLOR_WHEEL_TEST_WRAPPED_ARCH_END_HUE, COLOR_WHEEL_TEST_DIM_BRIGHTNESS, TEST_BRIGHTNESS_SCALE_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_3, COL_9)]);

    // 2. Out-of-bounds cursorIndex clamping for coarse (< 0 -> 0, >= 32 -> 31)
    grid->displayColorWheelCoarse(COLOR_WHEEL_TEST_BASE_HUE_ZERO, COLOR_WHEEL_TEST_CURSOR_NEGATIVE);
    TEST_ASSERT_EQUAL_UINT32(packCompensatedMockColor(colorWheelCoarseHue(COLOR_WHEEL_TEST_BASE_HUE_ZERO, COLOR_WHEEL_TEST_COARSE_IDX_0), MOCK_BRIGHTNESS_SOLID, TEST_BRIGHTNESS_SCALE_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_0, COL_0)]);

    grid->displayColorWheelCoarse(COLOR_WHEEL_TEST_BASE_HUE_ZERO, COLOR_WHEEL_TEST_CURSOR_OVER_COARSE);
    TEST_ASSERT_EQUAL_UINT32(packCompensatedMockColor(colorWheelCoarseHue(COLOR_WHEEL_TEST_BASE_HUE_ZERO, COLOR_WHEEL_COARSE_LAST_INDEX), MOCK_BRIGHTNESS_SOLID, TEST_BRIGHTNESS_SCALE_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_1, COL_0)]);

    // 3. Out-of-bounds cursorIndex clamping for fine (< 0 -> 0, >= 16 -> 15)
    grid->displayColorWheelFine(COLOR_WHEEL_TEST_CENTER_HUE, COLOR_WHEEL_TEST_CURSOR_NEGATIVE);
    uint16_t expectedMinFineHue = static_cast<uint16_t>(COLOR_WHEEL_TEST_CENTER_HUE - (COLOR_WHEEL_FINE_MIDPOINT * COLOR_WHEEL_FINE_HUE_STEP));
    TEST_ASSERT_EQUAL_UINT32(packCompensatedMockColor(expectedMinFineHue, MOCK_BRIGHTNESS_SOLID, TEST_BRIGHTNESS_SCALE_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_3, COL_0)]);

    grid->displayColorWheelFine(COLOR_WHEEL_TEST_CENTER_HUE, COLOR_WHEEL_TEST_CURSOR_OVER_FINE);
    uint16_t expectedMaxFineHue = static_cast<uint16_t>(COLOR_WHEEL_TEST_CENTER_HUE + ((COLOR_WHEEL_FINE_LAST_INDEX - COLOR_WHEEL_FINE_MIDPOINT) * COLOR_WHEEL_FINE_HUE_STEP));
    TEST_ASSERT_EQUAL_UINT32(packCompensatedMockColor(expectedMaxFineHue, MOCK_BRIGHTNESS_SOLID, TEST_BRIGHTNESS_SCALE_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(ROW_3, COL_9)]);

    // 4. Coarse -> Fine mode switch with the same cursorIndex clears the 16 bottom perimeter pixels
    grid->displayColorWheelCoarse(COLOR_WHEEL_TEST_BASE_HUE_ZERO, COLOR_WHEEL_TEST_SHARED_CURSOR);
    TEST_ASSERT_EQUAL(EXPECTED_GRID_NUM_PIXELS, (int)mockNeoPixelState.size());

    grid->displayColorWheelFine(COLOR_WHEEL_TEST_CENTER_HUE, COLOR_WHEEL_TEST_SHARED_CURSOR);
    TEST_ASSERT_EQUAL(COLOR_WHEEL_FINE_ARCH_EXPECTED_LIT_BLINK_ON, (int)mockNeoPixelState.size());
    assertBottomPerimeterState(PIXEL_NOT_SET);

    // 5. Fine -> Coarse mode switch (e.g. CLEAR) re-illuminates all 16 bottom perimeter pixels
    grid->displayColorWheelCoarse(COLOR_WHEEL_TEST_BASE_HUE_ZERO, COLOR_WHEEL_TEST_SHARED_CURSOR);
    TEST_ASSERT_EQUAL(EXPECTED_GRID_NUM_PIXELS, (int)mockNeoPixelState.size());
    assertBottomPerimeterState(PIXEL_IS_SET);
}

#define COMP_HUE_RED 0u
#define COMP_HUE_ORANGE 5461u
#define COMP_HUE_YELLOW 10923u
#define COMP_HUE_CHARTREUSE 16384u
#define COMP_HUE_GREEN 21845u
#define COMP_HUE_CYAN 32768u
#define COMP_HUE_BLUE 43691u
#define COMP_HUE_MAGENTA 54613u
#define COMP_HUE_MAX_WRAP 65535u
#define COMP_FACTOR_TOLERANCE 0.001f
#define COMP_FACTOR_PRIMARY 1.0f
#define COMP_FACTOR_MIXED (1.0f / (1.0f + HUE_MIXED_BRIGHTNESS_FACTOR))
#define COMP_FACTOR_INTERMEDIATE (1.0f / (1.0f + (0.5f * HUE_MIXED_BRIGHTNESS_FACTOR)))
#define COMP_BRIGHTNESS_MIXED_FULL 85u       // round(128 / 1.5) = 85
#define COMP_BRIGHTNESS_MIXED_REM_FULL 17u   // (int)(85 * 0.2) = 17
#define COMP_BRIGHTNESS_ORANGE_FULL 102u     // round(128 / 1.25) = 102
#define COMP_BRIGHTNESS_ORANGE_REM_FULL 20u  // (int)(102 * 0.2) = 20
#define COMP_BRIGHTNESS_PRIMARY_REM_HALF 12u // (int)(64 * 0.2) = 12
#define COMP_BRIGHTNESS_MIXED_HALF 43u       // round(128 * 0.5 / 1.5) = 43
#define COMP_BRIGHTNESS_MIXED_REM_HALF 8u    // (int)(43 * 0.2) = 8
#define COMP_BRIGHTNESS_ORANGE_HALF 51u      // round(128 * 0.5 / 1.25) = 51
#define COMP_BRIGHTNESS_ORANGE_REM_HALF 10u  // (int)(51 * 0.2) = 10
#define COMP_ROW_RED 0
#define COMP_ROW_ORANGE 1
#define COMP_ROW_YELLOW 2
#define COMP_ROW_GREEN 3
#define COMP_ROW_CYAN 4
#define COMP_ROW_BLUE 5
#define COMP_ROW_MAGENTA 6
#define COMP_COL_SOLID 0
#define COMP_COL_REMAINDER 1
#define COMP_COL_BLINK_SOLID 1
#define COMP_COL_BLINK_REMAINDER 2
#define COMP_PREGAME_EXISTING_ROW 0
#define COMP_PREGAME_PENDING_ROW 5
#define COMP_PLAYER_COUNT 7

static void assertRowCompensatedColors(int row, uint16_t hue, uint8_t solidBrightness, uint8_t remBrightness) {
    TEST_ASSERT_EQUAL_UINT32(packMockColor(hue, solidBrightness),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(row, COMP_COL_SOLID)]);
    TEST_ASSERT_EQUAL_UINT32(packMockColor(hue, remBrightness),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(row, COMP_COL_REMAINDER)]);
}

// Verifies pure primaries (Red, Green, Blue; t=0) and upper wraparound (65535) receive 1.00x
// brightness, 50/50 mixed corners (Yellow, Cyan, Magenta; t=1) receive 1 / (1 + k), ascending and
// descending sextant midpoints (Orange, Chartreuse; t=0.5) scale smoothly, and solid bars,
// remainder pixels, blinking at-risk extensions, pregame existing/pending rows, and tiny-scale
// >= 1 clamping all apply compensation alongside _brightnessScale.
void test_LedProgressGrid_MixedColorBrightnessCompensation(void) {
    // 1. Direct factor verification across primaries, wraparound, mixed corners, and both sextant slopes
    TEST_ASSERT_FLOAT_WITHIN(COMP_FACTOR_TOLERANCE, COMP_FACTOR_PRIMARY, LedProgressGrid::getHueBrightnessFactor(COMP_HUE_RED));
    TEST_ASSERT_FLOAT_WITHIN(COMP_FACTOR_TOLERANCE, COMP_FACTOR_PRIMARY, LedProgressGrid::getHueBrightnessFactor(COMP_HUE_GREEN));
    TEST_ASSERT_FLOAT_WITHIN(COMP_FACTOR_TOLERANCE, COMP_FACTOR_PRIMARY, LedProgressGrid::getHueBrightnessFactor(COMP_HUE_BLUE));
    TEST_ASSERT_FLOAT_WITHIN(COMP_FACTOR_TOLERANCE, COMP_FACTOR_PRIMARY, LedProgressGrid::getHueBrightnessFactor(COMP_HUE_MAX_WRAP));
    TEST_ASSERT_FLOAT_WITHIN(COMP_FACTOR_TOLERANCE, COMP_FACTOR_MIXED, LedProgressGrid::getHueBrightnessFactor(COMP_HUE_YELLOW));
    TEST_ASSERT_FLOAT_WITHIN(COMP_FACTOR_TOLERANCE, COMP_FACTOR_MIXED, LedProgressGrid::getHueBrightnessFactor(COMP_HUE_CYAN));
    TEST_ASSERT_FLOAT_WITHIN(COMP_FACTOR_TOLERANCE, COMP_FACTOR_MIXED, LedProgressGrid::getHueBrightnessFactor(COMP_HUE_MAGENTA));
    TEST_ASSERT_FLOAT_WITHIN(COMP_FACTOR_TOLERANCE, COMP_FACTOR_INTERMEDIATE, LedProgressGrid::getHueBrightnessFactor(COMP_HUE_ORANGE));
    TEST_ASSERT_FLOAT_WITHIN(COMP_FACTOR_TOLERANCE, COMP_FACTOR_INTERMEDIATE, LedProgressGrid::getHueBrightnessFactor(COMP_HUE_CHARTREUSE));

    // 2. Register 7 players (1 row each: rows 0..6) with 1,500 / 10,000 pts (1 full col + 0.5 remainder col)
    grid->setTargetScore(TEST_TARGET_SCORE_DEFAULT);
    grid->addPlayer(COMP_HUE_RED);
    grid->addPlayer(COMP_HUE_ORANGE);
    grid->addPlayer(COMP_HUE_YELLOW);
    grid->addPlayer(COMP_HUE_GREEN);
    grid->addPlayer(COMP_HUE_CYAN);
    grid->addPlayer(COMP_HUE_BLUE);
    grid->addPlayer(COMP_HUE_MAGENTA);

    std::vector<int> scores(COMP_PLAYER_COUNT, TEST_SCORE_1500);

    // At 1.0x brightness scale
    grid->setBrightnessScale(TEST_BRIGHTNESS_SCALE_FULL);
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);

    assertRowCompensatedColors(COMP_ROW_RED, COMP_HUE_RED, MOCK_BRIGHTNESS_SOLID, MOCK_BRIGHTNESS_HALF_REMAINDER);
    assertRowCompensatedColors(COMP_ROW_GREEN, COMP_HUE_GREEN, MOCK_BRIGHTNESS_SOLID, MOCK_BRIGHTNESS_HALF_REMAINDER);
    assertRowCompensatedColors(COMP_ROW_BLUE, COMP_HUE_BLUE, MOCK_BRIGHTNESS_SOLID, MOCK_BRIGHTNESS_HALF_REMAINDER);
    assertRowCompensatedColors(COMP_ROW_YELLOW, COMP_HUE_YELLOW, COMP_BRIGHTNESS_MIXED_FULL, COMP_BRIGHTNESS_MIXED_REM_FULL);
    assertRowCompensatedColors(COMP_ROW_CYAN, COMP_HUE_CYAN, COMP_BRIGHTNESS_MIXED_FULL, COMP_BRIGHTNESS_MIXED_REM_FULL);
    assertRowCompensatedColors(COMP_ROW_MAGENTA, COMP_HUE_MAGENTA, COMP_BRIGHTNESS_MIXED_FULL, COMP_BRIGHTNESS_MIXED_REM_FULL);
    assertRowCompensatedColors(COMP_ROW_ORANGE, COMP_HUE_ORANGE, COMP_BRIGHTNESS_ORANGE_FULL, COMP_BRIGHTNESS_ORANGE_REM_FULL);

    // 3. Mixed-hue blinking at-risk extension (Cyan: 1500 banked + 1000 blinking = 2.5 cols with blink ON)
    alignMillisToBlinkOn();
    grid->update(scores.data(), scores.size(), COMP_ROW_CYAN, TEST_SCORE_1000);
    TEST_ASSERT_EQUAL_UINT32(packMockColor(COMP_HUE_CYAN, COMP_BRIGHTNESS_MIXED_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(COMP_ROW_CYAN, COMP_COL_BLINK_SOLID)]);
    TEST_ASSERT_EQUAL_UINT32(packMockColor(COMP_HUE_CYAN, COMP_BRIGHTNESS_MIXED_REM_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(COMP_ROW_CYAN, COMP_COL_BLINK_REMAINDER)]);

    // 4. At 0.5x brightness scale (combined single-step scaling with hue compensation)
    grid->setBrightnessScale(TEST_BRIGHTNESS_SCALE_HALF);
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);

    assertRowCompensatedColors(COMP_ROW_RED, COMP_HUE_RED, MOCK_BRIGHTNESS_HALF, COMP_BRIGHTNESS_PRIMARY_REM_HALF);
    assertRowCompensatedColors(COMP_ROW_YELLOW, COMP_HUE_YELLOW, COMP_BRIGHTNESS_MIXED_HALF, COMP_BRIGHTNESS_MIXED_REM_HALF);
    assertRowCompensatedColors(COMP_ROW_CYAN, COMP_HUE_CYAN, COMP_BRIGHTNESS_MIXED_HALF, COMP_BRIGHTNESS_MIXED_REM_HALF);
    assertRowCompensatedColors(COMP_ROW_ORANGE, COMP_HUE_ORANGE, COMP_BRIGHTNESS_ORANGE_HALF, COMP_BRIGHTNESS_ORANGE_REM_HALF);

    // 5. Tiny positive brightness scale on a mixed hue still clamps non-zero output to >= 1
    grid->setBrightnessScale(TEST_BRIGHTNESS_SCALE_TINY);
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    TEST_ASSERT_EQUAL_UINT32(packMockColor(COMP_HUE_CYAN, MOCK_BRIGHTNESS_MIN_CLAMPED),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(COMP_ROW_CYAN, COMP_COL_SOLID)]);

    // 6. Mixed-hue displayPlayersPregame() compensates both existing player and pendingPlayerHue (blink ON)
    grid->reset();
    grid->setBrightnessScale(TEST_BRIGHTNESS_SCALE_FULL);
    grid->addPlayer(COMP_HUE_CYAN);
    alignMillisToBlinkOn();
    grid->displayPlayersPregame(COMP_HUE_YELLOW);
    TEST_ASSERT_EQUAL_UINT32(packMockColor(COMP_HUE_CYAN, COMP_BRIGHTNESS_MIXED_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(COMP_PREGAME_EXISTING_ROW, COL_0)]);
    TEST_ASSERT_EQUAL_UINT32(packMockColor(COMP_HUE_YELLOW, COMP_BRIGHTNESS_MIXED_FULL),
                             mockNeoPixelState[LedProgressGrid::get_pixel_index(COMP_PREGAME_PENDING_ROW, COL_0)]);
}

// Verifies removeLastPlayer() returns false when empty, clears isMaxPlayersReached(),
// invalidates cached state, and recomputes pre-game row layouts cleanly (2 players -> 1 player).
void test_LedProgressGrid_RemoveLastPlayer(void) {
    const uint16_t FIRST_PLAYER_HUE = 0;
    const uint16_t SECOND_PLAYER_HUE = 20000;
    const int ONE_PLAYER_ROW_2 = 2;
    const int TWO_PLAYER_P1_ROW_0 = 0;
    const int FULL_PLAYER_COUNT = MAX_PLAYERS;

    TEST_ASSERT_FALSE(grid->removeLastPlayer());

    for (int i = 0; i < FULL_PLAYER_COUNT; ++i) {
        grid->addPlayer(FIRST_PLAYER_HUE);
    }
    TEST_ASSERT_TRUE(grid->isMaxPlayersReached());
    TEST_ASSERT_TRUE(grid->removeLastPlayer());
    TEST_ASSERT_FALSE(grid->isMaxPlayersReached());

    // Verify pre-game layout transitions from 2 players (P1 on rows 0-2) back to 1 player (P1 on rows 2-5).
    grid->reset();
    grid->addPlayer(FIRST_PLAYER_HUE);
    grid->addPlayer(SECOND_PLAYER_HUE);
    grid->displayPlayersPregame(std::nullopt);
    TEST_ASSERT_EQUAL(PIXEL_IS_SET, mockNeoPixelState.count(LedProgressGrid::get_pixel_index(TWO_PLAYER_P1_ROW_0, COL_0)));

    TEST_ASSERT_TRUE(grid->removeLastPlayer());
    grid->displayPlayersPregame(std::nullopt);
    TEST_ASSERT_EQUAL(PIXEL_NOT_SET, mockNeoPixelState.count(LedProgressGrid::get_pixel_index(TWO_PLAYER_P1_ROW_0, COL_0)));
    TEST_ASSERT_EQUAL(PIXEL_IS_SET, mockNeoPixelState.count(LedProgressGrid::get_pixel_index(ONE_PLAYER_ROW_2, COL_0)));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_LedProgressGrid_InitialState);
    RUN_TEST(test_LedProgressGrid_AddPlayer);
    RUN_TEST(test_LedProgressGrid_MaxPlayers);
    RUN_TEST(test_LedProgressGrid_Optimization);
    RUN_TEST(test_LedProgressGrid_Pregame_Blink_Optimization);
    RUN_TEST(test_LedProgressGrid_Update_Basic);
    RUN_TEST(test_LedProgressGrid_InsufficientScores);
    RUN_TEST(test_LedProgressGrid_SetTargetScore);
    RUN_TEST(test_LedProgressGrid_MaxScore_Exact);
    RUN_TEST(test_LedProgressGrid_MaxScore_IncludesAtRisk);
    RUN_TEST(test_LedProgressGrid_MaxScore_Shrinking);
    RUN_TEST(test_LedProgressGrid_SerpentinePixelIndex);
    RUN_TEST(test_LedProgressGrid_TenColumnProgressFill);
    RUN_TEST(test_LedProgressGrid_BrightnessScale_AndPreview);
    RUN_TEST(test_LedProgressGrid_ColorWheelCoarse);
    RUN_TEST(test_LedProgressGrid_ColorWheelFine);
    RUN_TEST(test_LedProgressGrid_ColorWheelEdgeCases);
    RUN_TEST(test_LedProgressGrid_MixedColorBrightnessCompensation);
    RUN_TEST(test_LedProgressGrid_RemoveLastPlayer);
    return UNITY_END();
}
