#include <unity.h>
#include <map>
#include <vector>
#include "FarkleWarningLights.h"
#include "PlayerLayout.h"
#include "FastLED.h"
#include "Arduino.h"

// Access global mock state
extern std::map<uint16_t, CRGB> mockFastLedState;
extern int mockFastLedShowCount;

FarkleWarningLights* lights;

// Color Constants for Testing (Format: 0xHHSSVV - 8-bit mock FastLED HSV encoding: (h8 << 16) | (s << 8) | v)
// White: h8=0, s=0, v=128
#define COLOR_WHITE_DIM 0x000080u
// Yellow (10922 >> 8 = 42 = 0x2A): h8=0x2A, s=255, v=128
#define COLOR_YELLOW_DIM 0x2AFF80u
// Red: h8=0, s=255, v=128
#define COLOR_RED_DIM 0x00FF80u
// Off
#define COLOR_OFF 0x000000u

// Full Brightness Colors (for Alternate/Pain mode)
// Red Full: h8=0, s=255, v=255
#define COLOR_RED_FULL 0x00FFFFu
// Yellow Full: h8=42 (0x2A), s=255, v=255
#define COLOR_YELLOW_FULL 0x2AFFFFu
// Mid-Transition (Red->Yellow, 5461 >> 8 = 21 = 0x15): h8=0x15, s=255, v=255
#define COLOR_TRANSITION_MID_FULL 0x15FFFFu

#define TEST_SHOW_COUNT_ZERO 0
#define TEST_PLAYER_COUNT_4 4
#define TEST_PLAYER_COUNT_2 2
#define TEST_PLAYER_INDEX_0 0
#define TEST_NO_BLINK_PLAYER -1
#define TEST_CYCLE_MS 1000
#define TEST_ADVANCE_399MS 399
#define TEST_ADVANCE_51MS 51
#define TEST_ADVANCE_50MS 50

void setUp(void) {
    mockFastLedState.clear();
    mockFastLedShowCount = TEST_SHOW_COUNT_ZERO;
    lights = new FarkleWarningLights(A1);
    lights->begin();
}

void tearDown(void) {
    delete lights;
}

// Verifies active-player blinking turn cue and idle player warning colors across 4 players.
void test_Update_SetsCorrectColorsAndBrightness(void) {
    int farkleCounts[] = {0, 1, 2, 0}; // P0: 0 (Active), P1: 1, P2: 2, P3: 0
    int playerCount = TEST_PLAYER_COUNT_4;
    int blinkingPlayerIndex = TEST_PLAYER_INDEX_0;
    bool isBlinking = true;

    lights->update(farkleCounts, playerCount, blinkingPlayerIndex, isBlinking);

    // P0: Indices 0, 1. Active. 0 Farkles -> White. Brightness 128.
    TEST_ASSERT_EQUAL_HEX32(COLOR_WHITE_DIM, mockFastLedState[0].pack());
    TEST_ASSERT_EQUAL_HEX32(COLOR_WHITE_DIM, mockFastLedState[1].pack());

    // P1: Indices 2, 3. Idle. 1 Farkle -> Yellow. Brightness 128.
    TEST_ASSERT_EQUAL_HEX32(COLOR_YELLOW_DIM, mockFastLedState[2].pack());
    TEST_ASSERT_EQUAL_HEX32(COLOR_YELLOW_DIM, mockFastLedState[3].pack());

    // P2: Indices 4, 5. Idle. 2 Farkles -> Red. Brightness 128.
    TEST_ASSERT_EQUAL_HEX32(COLOR_RED_DIM, mockFastLedState[4].pack());
    TEST_ASSERT_EQUAL_HEX32(COLOR_RED_DIM, mockFastLedState[5].pack());

    // P3: Indices 6, 7. Idle. 0 Farkles -> Off.
    TEST_ASSERT_EQUAL_HEX32(COLOR_OFF, mockFastLedState[6].pack());
    TEST_ASSERT_EQUAL_HEX32(COLOR_OFF, mockFastLedState[7].pack());
}

// Verifies that passing blinkingPlayerIndex = -1 renders all players solid (no active turn indicator).
void test_Update_NoBlinkingPlayer_AllSolid(void) {
    int farkleCounts[] = {0, 1, 2, 0};
    int playerCount = TEST_PLAYER_COUNT_4;
    int blinkingPlayerIndex = TEST_NO_BLINK_PLAYER;
    bool isBlinking = true;

    lights->update(farkleCounts, playerCount, blinkingPlayerIndex, isBlinking);

    TEST_ASSERT_EQUAL_HEX32(COLOR_OFF, mockFastLedState[0].pack());
    TEST_ASSERT_EQUAL_HEX32(COLOR_OFF, mockFastLedState[1].pack());
    TEST_ASSERT_EQUAL_HEX32(COLOR_YELLOW_DIM, mockFastLedState[2].pack());
    TEST_ASSERT_EQUAL_HEX32(COLOR_RED_DIM, mockFastLedState[4].pack());
    TEST_ASSERT_EQUAL_HEX32(COLOR_OFF, mockFastLedState[6].pack());
}

// Verifies active player turn indicator toggles between OFF and White with isBlinking.
void test_BlinkLogic(void) {
    int farkleCounts[] = {0, 0};
    int playerCount = TEST_PLAYER_COUNT_2;
    int blinkingPlayerIndex = TEST_PLAYER_INDEX_0;
    bool isBlinking = false;

    lights->update(farkleCounts, playerCount, blinkingPlayerIndex, isBlinking);
    TEST_ASSERT_EQUAL_HEX32(COLOR_OFF, mockFastLedState[0].pack());

    isBlinking = true;
    lights->update(farkleCounts, playerCount, blinkingPlayerIndex, isBlinking);
    TEST_ASSERT_EQUAL_HEX32(COLOR_WHITE_DIM, mockFastLedState[0].pack());
}

// Verifies smooth full-brightness Red <-> Yellow alarm transition over the 1000ms penalty cycle.
void test_Alternate_SmoothTransition(void) {
    int playerCount = TEST_PLAYER_COUNT_4;
    int currentPlayerIndex = TEST_PLAYER_INDEX_0;

    unsigned long current = millis();
    unsigned long offset = TEST_CYCLE_MS - (current % TEST_CYCLE_MS);
    advance_millis(offset);

    // T=0ms: Red Phase (0-400ms)
    lights->alternate(currentPlayerIndex, playerCount);
    TEST_ASSERT_EQUAL_HEX32(COLOR_RED_FULL, mockFastLedState[0].pack());
    TEST_ASSERT_EQUAL_HEX32(COLOR_RED_FULL, mockFastLedState[1].pack());

    // T=399ms: Still Red
    advance_millis(TEST_ADVANCE_399MS);
    lights->alternate(currentPlayerIndex, playerCount);
    TEST_ASSERT_EQUAL_HEX32(COLOR_RED_FULL, mockFastLedState[0].pack());

    // T=450ms: Mid-Transition Red->Yellow (400-500ms)
    advance_millis(TEST_ADVANCE_51MS);
    lights->alternate(currentPlayerIndex, playerCount);
    TEST_ASSERT_EQUAL_HEX32(COLOR_TRANSITION_MID_FULL, mockFastLedState[0].pack());

    // T=500ms: Yellow Phase (500-900ms)
    advance_millis(TEST_ADVANCE_50MS);
    lights->alternate(currentPlayerIndex, playerCount);
    TEST_ASSERT_EQUAL_HEX32(COLOR_YELLOW_FULL, mockFastLedState[0].pack());

    // T=899ms: Still Yellow
    advance_millis(TEST_ADVANCE_399MS);
    lights->alternate(currentPlayerIndex, playerCount);
    TEST_ASSERT_EQUAL_HEX32(COLOR_YELLOW_FULL, mockFastLedState[0].pack());

    // T=950ms: Mid-Transition Yellow->Red (900-1000ms)
    advance_millis(TEST_ADVANCE_51MS);
    lights->alternate(currentPlayerIndex, playerCount);
    TEST_ASSERT_EQUAL_HEX32(COLOR_TRANSITION_MID_FULL, mockFastLedState[0].pack());

    // T=1000ms: Back to Red
    advance_millis(TEST_ADVANCE_50MS);
    lights->alternate(currentPlayerIndex, playerCount);
    TEST_ASSERT_EQUAL_HEX32(COLOR_RED_FULL, mockFastLedState[0].pack());
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_Update_SetsCorrectColorsAndBrightness);
    RUN_TEST(test_Update_NoBlinkingPlayer_AllSolid);
    RUN_TEST(test_BlinkLogic);
    RUN_TEST(test_Alternate_SmoothTransition);
    return UNITY_END();
}
