#include <unity.h>
#include <map>
#include <vector>
#include <iostream>
#include "LedProgressGrid.h"
#include "FastLED.h"
#include "Arduino.h"

// Hardware & Dimension Constants
#define TEST_LED_GRID_PIN A0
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
#define TEST_BLINK_ADVANCE_100MS 100
#define TEST_BLINK_ADVANCE_50MS 50
#define TEST_BLINK_ADVANCE_450MS 450

// Expected Packed Mock FastLED Colors (mock hsv2rgb_spectrum stores (h8, s, v) when v > 0, or 0x000000 when v == 0)
#define TEST_HUE_8BIT ((uint32_t)(TEST_HUE >> 8))
#define MOCK_SATURATION_FULL 255u
#define MOCK_BRIGHTNESS_SOLID 128u
#define MOCK_BRIGHTNESS_HALF_REMAINDER 25u // 4th-degree polynomial y(0.5) = 0.2 -> (int)(128 * 0.2) = 25
#define EXPECTED_COLOR_FULL ((TEST_HUE_8BIT << 16) | (MOCK_SATURATION_FULL << 8) | MOCK_BRIGHTNESS_SOLID)
#define EXPECTED_COLOR_HALF_REMAINDER ((TEST_HUE_8BIT << 16) | (MOCK_SATURATION_FULL << 8) | MOCK_BRIGHTNESS_HALF_REMAINDER)
#define EXPECTED_COLOR_OFF 0x000000u

// Access global mock state
extern std::map<uint16_t, CRGB> mockFastLedState;
extern int mockFastLedShowCount;
extern int mockFastLedRegisteredCount;

LedProgressGrid* grid;

void setUp(void) {
    mockFastLedState.clear();
    mockFastLedShowCount = TEST_SHOW_COUNT_ZERO;
    mockFastLedRegisteredCount = TEST_SHOW_COUNT_ZERO;
    grid = new LedProgressGrid(TEST_LED_GRID_PIN);
    grid->begin();
}

void tearDown(void) {
    delete grid;
}

// Verifies that begin() (via reset()) registers 80 FastLED pixels and clears all of them to Black.
void test_LedProgressGrid_InitialState(void) {
    TEST_ASSERT_EQUAL(EXPECTED_GRID_NUM_PIXELS, mockFastLedRegisteredCount);
    for (int i = ROW_0; i < EXPECTED_GRID_NUM_PIXELS; ++i) {
        TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_OFF, mockFastLedState[(uint16_t)i].pack());
    }
}

// Verifies that adding players returns sequential 0-based player indices.
void test_LedProgressGrid_AddPlayer(void) {
    int p1 = grid->addPlayer(TEST_HUE);
    int p2 = grid->addPlayer(TEST_HUE);

    TEST_ASSERT_EQUAL(TEST_PLAYER_INDEX_0, p1);
    TEST_ASSERT_EQUAL(TEST_PLAYER_INDEX_1, p2);
}

// Verifies that repeated update() calls with identical state skip redundant showLeds() calls.
void test_LedProgressGrid_Optimization(void) {
    std::vector<int> scores = {TEST_SCORE_1000, TEST_SCORE_2000};
    grid->addPlayer(TEST_HUE);
    grid->addPlayer(TEST_HUE);

    mockFastLedShowCount = TEST_SHOW_COUNT_ZERO;
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    int count1 = mockFastLedShowCount;
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ONE, count1);

    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    int count2 = mockFastLedShowCount;
    TEST_ASSERT_EQUAL(count1, count2);

    // Changing state should trigger showLeds()
    scores[TEST_PLAYER_INDEX_0] = TEST_SCORE_1100;
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    TEST_ASSERT_EQUAL(count1 + TEST_SHOW_COUNT_ONE, mockFastLedShowCount);
}

// Verifies that pregame blinking only triggers hardware refreshes when the 500ms blink phase flips.
void test_LedProgressGrid_Pregame_Blink_Optimization(void) {
    grid->reset();
    mockFastLedShowCount = TEST_SHOW_COUNT_ZERO;

    // Force 100ms (< 500ms blink threshold)
    advance_millis(TEST_BLINK_ADVANCE_100MS);
    grid->displayPlayersPregame(TEST_HUE);
    int count1 = mockFastLedShowCount;
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ONE, count1);

    // Call again at same time
    grid->displayPlayersPregame(TEST_HUE);
    TEST_ASSERT_EQUAL(count1, mockFastLedShowCount);

    // Advance 50ms (still < 500ms, so blink state unchanged)
    advance_millis(TEST_BLINK_ADVANCE_50MS);
    grid->displayPlayersPregame(TEST_HUE);
    TEST_ASSERT_EQUAL(count1, mockFastLedShowCount);

    // Advance to 600ms (blink state changes)
    advance_millis(TEST_BLINK_ADVANCE_450MS);
    grid->displayPlayersPregame(TEST_HUE);
    TEST_ASSERT_EQUAL(count1 + TEST_SHOW_COUNT_ONE, mockFastLedShowCount);
}

// Verifies that 50% progress (5,000 / 10,000) fills exactly 5 of 10 columns across single-player rows (2-5) in serpentine order.
void test_LedProgressGrid_Update_Basic(void) {
    grid->addPlayer(TEST_HUE);
    std::vector<int> scores = {TEST_SCORE_5000};
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);

    // 1 player occupies rows 2, 3, 4, 5. 5000 / 10000 = 0.5 -> 5 solid pixels (cols 0..4), cols 5..9 OFF.
    for (int col = COL_0; col <= COL_4; ++col) {
        TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockFastLedState[LedProgressGrid::get_pixel_index(ROW_2, col)].pack());
        TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockFastLedState[LedProgressGrid::get_pixel_index(ROW_3, col)].pack());
    }
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_OFF, mockFastLedState[LedProgressGrid::get_pixel_index(ROW_2, COL_5)].pack());
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_OFF, mockFastLedState[LedProgressGrid::get_pixel_index(ROW_3, COL_5)].pack());
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_OFF, mockFastLedState[LedProgressGrid::get_pixel_index(ROW_2, COL_6)].pack());
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_OFF, mockFastLedState[LedProgressGrid::get_pixel_index(ROW_3, COL_6)].pack());
}

// Verifies that update() safely exits early without calling showLeds() if fewer scores than registered players are passed.
void test_LedProgressGrid_InsufficientScores(void) {
    grid->addPlayer(TEST_HUE);
    std::vector<int> emptyScores;

    mockFastLedShowCount = TEST_SHOW_COUNT_ZERO;
    grid->update(emptyScores.data(), emptyScores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);

    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ZERO, mockFastLedShowCount);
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
    mockFastLedShowCount = TEST_SHOW_COUNT_ZERO;
    grid->addPlayer(TEST_HUE);
    std::vector<int> scores = {TEST_SCORE_1000};

    // Default target is 10000: 1000/10000 = 0.1 -> 1 full column out of 10
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);
    int showCount1 = mockFastLedShowCount;
    TEST_ASSERT_EQUAL(TEST_SHOW_COUNT_ONE, showCount1);
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockFastLedState[LedProgressGrid::get_pixel_index(ROW_2, COL_0)].pack());
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_OFF, mockFastLedState[LedProgressGrid::get_pixel_index(ROW_2, COL_9)].pack());

    // Lower target to 1000: 1000/1000 = 1.0 -> all 10 columns filled
    grid->setTargetScore(TEST_TARGET_SCORE_LOW);
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);

    TEST_ASSERT_EQUAL(showCount1 + TEST_SHOW_COUNT_ONE, mockFastLedShowCount);
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockFastLedState[LedProgressGrid::get_pixel_index(ROW_2, COL_9)].pack());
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
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_HALF_REMAINDER, mockFastLedState[PIXEL_INDEX_R0_C0].pack());
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_OFF, mockFastLedState[PIXEL_INDEX_R0_C1].pack());

    // Row 1 (1500 pts = 1.5 cols)
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockFastLedState[PIXEL_INDEX_R1_C0].pack());
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_HALF_REMAINDER, mockFastLedState[PIXEL_INDEX_R1_C1].pack());
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_OFF, mockFastLedState[PIXEL_INDEX_R1_C2].pack());

    // Row 7 (10000 pts = 10 full cols, pixels 70..79, no out-of-bounds entry at pixel 80)
    for (int col = COL_0; col <= COL_9; ++col) {
        int pixelIdx = LedProgressGrid::get_pixel_index(ROW_7, col);
        TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockFastLedState[pixelIdx].pack());
    }
    TEST_ASSERT_EQUAL(PIXEL_NOT_SET, mockFastLedState.count(PIXEL_INDEX_OUT_OF_BOUNDS));

    // Case 2: 1000 pts on Row 0 (even) -> exactly 1 full column -> col 0 (pixel 9) full, col 1 (pixel 8) OFF
    scores[TEST_PLAYER_INDEX_0] = TEST_SCORE_1000;
    grid->update(scores.data(), scores.size(), TEST_PLAYER_INDEX_0, TEST_SCORE_ZERO);

    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_FULL, mockFastLedState[PIXEL_INDEX_R0_C0].pack());
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_OFF, mockFastLedState[PIXEL_INDEX_R0_C1].pack());
    TEST_ASSERT_EQUAL_UINT32(EXPECTED_COLOR_OFF, mockFastLedState[PIXEL_INDEX_R0_C2].pack());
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
    return UNITY_END();
}
