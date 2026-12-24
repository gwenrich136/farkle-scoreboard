#include <unity.h>
#include <map>
#include <vector>
#include "FarkleWarningLights.h"
#include "PlayerLayout.h"
#include "Adafruit_NeoPixel.h"
#include "Arduino.h"

// Access global mock state
extern std::map<uint16_t, uint32_t> mockNeoPixelState;
extern int mockNeoPixelShowCount;

FarkleWarningLights* lights;

// Color Constants for Testing (Format: 0xHHSSVVVV - specific to mock implementation logic)
// White: h=0, s=0, v=128
const uint32_t COLOR_WHITE_DIM = 0x00000080;
// Yellow (Hue ~10922): h=10922(0x2AAA), s=255, v=128
const uint32_t COLOR_YELLOW_DIM = 0x2AAAFF80;
// Red: h=0, s=255, v=128
const uint32_t COLOR_RED_DIM = 0x0000FF80;
// Off
const uint32_t COLOR_OFF = 0x00000000;

// Full Brightness Colors (for Alternate/Pain mode)
// Red Full: h=0, s=255, v=255
const uint32_t COLOR_RED_FULL = 0x0000FFFF;
// Yellow Full: h=10922(0x2AAA), s=255, v=255
const uint32_t COLOR_YELLOW_FULL = 0x2AAAFFFF;
// Mid-Transition (Red->Yellow): h=5461(0x1555), s=255, v=255
const uint32_t COLOR_TRANSITION_MID_FULL = 0x1555FFFF;


void setUp(void) {
    mockNeoPixelState.clear();
    mockNeoPixelShowCount = 0;
    lights = new FarkleWarningLights(A1);
    lights->begin();
}

void tearDown(void) {
    delete lights;
}

void test_Update_SetsCorrectColorsAndBrightness(void) {
    // 4 Players
    int farkleCounts[] = {0, 1, 2, 0}; // P0: 0 (Active), P1: 1, P2: 2, P3: 0
    int playerCount = 4;
    int blinkingPlayerIndex = 0; // P0 is blinking
    bool isBlinking = true;

    // Player 0 (Blinking, 0 Farkles) -> White (50% brightness = 128)
    // Player 1 (Idle, 1 Farkle) -> Yellow (50% brightness = 128)
    // Player 2 (Idle, 2 Farkles) -> Red (50% brightness = 128)
    // Player 3 (Idle, 0 Farkles) -> Off

    lights->update(farkleCounts, playerCount, blinkingPlayerIndex, isBlinking);

    // P0: Indices 0, 1. Active. 0 Farkles -> White. Brightness 128.
    TEST_ASSERT_EQUAL_HEX32(COLOR_WHITE_DIM, mockNeoPixelState[0]);
    TEST_ASSERT_EQUAL_HEX32(COLOR_WHITE_DIM, mockNeoPixelState[1]);

    // P1: Indices 2, 3. Idle. 1 Farkle -> Yellow. Brightness 128.
    TEST_ASSERT_EQUAL_HEX32(COLOR_YELLOW_DIM, mockNeoPixelState[2]);
    TEST_ASSERT_EQUAL_HEX32(COLOR_YELLOW_DIM, mockNeoPixelState[3]);

    // P2: Indices 4, 5. Idle. 2 Farkles -> Red. Brightness 128.
    TEST_ASSERT_EQUAL_HEX32(COLOR_RED_DIM, mockNeoPixelState[4]);
    TEST_ASSERT_EQUAL_HEX32(COLOR_RED_DIM, mockNeoPixelState[5]);

    // P3: Indices 6, 7. Idle. 0 Farkles -> Off.
    TEST_ASSERT_EQUAL_HEX32(COLOR_OFF, mockNeoPixelState[6]);
    TEST_ASSERT_EQUAL_HEX32(COLOR_OFF, mockNeoPixelState[7]);
}

void test_Update_NoBlinkingPlayer_AllSolid(void) {
    // 4 Players, No one blinking (e.g. Banking phase)
    int farkleCounts[] = {0, 1, 2, 0};
    int playerCount = 4;
    int blinkingPlayerIndex = -1; // No one blinking
    bool isBlinking = true; // Should depend on valid index

    lights->update(farkleCounts, playerCount, blinkingPlayerIndex, isBlinking);

    // P0: Idle. 0 Farkles -> Off. (Was White when active)
    TEST_ASSERT_EQUAL_HEX32(COLOR_OFF, mockNeoPixelState[0]);
    TEST_ASSERT_EQUAL_HEX32(COLOR_OFF, mockNeoPixelState[1]);

    // P1: Idle. 1 Farkle -> Yellow (128).
    TEST_ASSERT_EQUAL_HEX32(COLOR_YELLOW_DIM, mockNeoPixelState[2]);

    // P2: Idle. 2 Farkles -> Red (128).
    TEST_ASSERT_EQUAL_HEX32(COLOR_RED_DIM, mockNeoPixelState[4]);

    // P3: Idle. 0 Farkles -> Off.
    TEST_ASSERT_EQUAL_HEX32(COLOR_OFF, mockNeoPixelState[6]);
}

void test_BlinkLogic(void) {
    int farkleCounts[] = {0, 0};
    int playerCount = 2;
    int blinkingPlayerIndex = 0;
    bool isBlinking = false; // OFF phase

    lights->update(farkleCounts, playerCount, blinkingPlayerIndex, isBlinking);

    // P0: Active, 0 Farkles. Blink OFF phase -> Color 0 (OFF).
    TEST_ASSERT_EQUAL_HEX32(COLOR_OFF, mockNeoPixelState[0]);

    // Enable Blink
    isBlinking = true;
    lights->update(farkleCounts, playerCount, blinkingPlayerIndex, isBlinking);

    // P0: Active, 0 Farkles. Blink ON phase -> White 128.
    TEST_ASSERT_EQUAL_HEX32(COLOR_WHITE_DIM, mockNeoPixelState[0]);
}

void test_Alternate_SmoothTransition(void) {
    // 4 Players, P0 is current
    int playerCount = 4;
    int currentPlayerIndex = 0;

    // Align to start of a second
    unsigned long current = millis();
    unsigned long offset = 1000 - (current % 1000);
    advance_millis(offset);
    // Now millis() % 1000 == 0

    // T=0ms: Red Phase (0-400ms)
    lights->alternate(currentPlayerIndex, playerCount);
    TEST_ASSERT_EQUAL_HEX32(COLOR_RED_FULL, mockNeoPixelState[0]);
    TEST_ASSERT_EQUAL_HEX32(COLOR_RED_FULL, mockNeoPixelState[1]);

    // T=399ms: Still Red
    advance_millis(399);
    lights->alternate(currentPlayerIndex, playerCount);
    TEST_ASSERT_EQUAL_HEX32(COLOR_RED_FULL, mockNeoPixelState[0]);

    // T=450ms: Mid-Transition Red->Yellow (400-500ms)
    // map(450, 400, 500, 0, 10922) -> 5461
    // Color: h=5461, s=255, v=255
    advance_millis(51); // 399 + 51 = 450
    lights->alternate(currentPlayerIndex, playerCount);
    TEST_ASSERT_EQUAL_HEX32(COLOR_TRANSITION_MID_FULL, mockNeoPixelState[0]);

    // T=500ms: Yellow Phase (500-900ms)
    // Hue 10922
    advance_millis(50); // 450 + 50 = 500
    lights->alternate(currentPlayerIndex, playerCount);
    TEST_ASSERT_EQUAL_HEX32(COLOR_YELLOW_FULL, mockNeoPixelState[0]);

    // T=899ms: Still Yellow
    advance_millis(399); // 500 + 399 = 899
    lights->alternate(currentPlayerIndex, playerCount);
    TEST_ASSERT_EQUAL_HEX32(COLOR_YELLOW_FULL, mockNeoPixelState[0]);

    // T=950ms: Mid-Transition Yellow->Red (900-1000ms)
    // map(950, 900, 1000, 10922, 0) -> 5461
    advance_millis(51); // 899 + 51 = 950
    lights->alternate(currentPlayerIndex, playerCount);
    TEST_ASSERT_EQUAL_HEX32(COLOR_TRANSITION_MID_FULL, mockNeoPixelState[0]);

    // T=1000ms: Back to Red
    advance_millis(50); // 950 + 50 = 1000 (0 mod 1000)
    lights->alternate(currentPlayerIndex, playerCount);
    TEST_ASSERT_EQUAL_HEX32(COLOR_RED_FULL, mockNeoPixelState[0]);
}

#define WARNING_SCALE_HALF 0.5f
#define WARNING_SCALE_TINY 0.001f
#define WARNING_SCALE_ZERO 0.0f
#define WARNING_SCALE_NEGATIVE -0.5f
#define WARNING_SCALE_OVER 2.0f
#define WARNING_COLOR_WHITE_HALF 0x00000040u    // h=0, s=0, v=round(128*0.5)=64
#define WARNING_COLOR_RED_PAIN_HALF 0x0000FF80u // h=0, s=255, v=round(255*0.5)=128
#define WARNING_COLOR_WHITE_MIN 0x00000001u     // h=0, s=0, v=1 (clamped >= 1)
#define WARNING_COLOR_RED_PAIN_MIN 0x0000FF01u  // h=0, s=255, v=1 (clamped >= 1)
#define WARNING_COLOR_WHITE_ZERO 0x00000000u    // h=0, s=0, v=0 (off at scale 0.0f)
#define WARNING_PLAYER_COUNT_FOUR 4
#define WARNING_ACTIVE_PLAYER_ZERO 0
#define WARNING_MS_PERIOD 1000
#define WARNING_SHOW_COUNT_ZERO 0
#define WARNING_SHOW_COUNT_ONE 1

// Verifies setBrightnessScale() scales standard (128) and alternate/pain (255) NeoPixel brightness,
// clamps non-zero outputs >= 1 and out-of-range scales to [0.0f, 1.0f], short-circuits unchanged scales,
// and confirms alternate() invalidates _lastState.isDirty so an identical update() refreshes.
void test_FarkleWarningLights_BrightnessScale(void) {
    int farkleCounts[] = {0, 0, 0, 0};

    // Baseline at full scale (1.0)
    lights->update(farkleCounts, WARNING_PLAYER_COUNT_FOUR, WARNING_ACTIVE_PLAYER_ZERO, true);
    TEST_ASSERT_EQUAL_HEX32(COLOR_WHITE_DIM, mockNeoPixelState[WARNING_ACTIVE_PLAYER_ZERO]);

    // Scale to 0.5 -> invalidates cache and refreshes standard brightness to 64
    mockNeoPixelShowCount = WARNING_SHOW_COUNT_ZERO;
    lights->setBrightnessScale(WARNING_SCALE_HALF);
    lights->update(farkleCounts, WARNING_PLAYER_COUNT_FOUR, WARNING_ACTIVE_PLAYER_ZERO, true);
    TEST_ASSERT_EQUAL(WARNING_SHOW_COUNT_ONE, mockNeoPixelShowCount);
    TEST_ASSERT_EQUAL_HEX32(WARNING_COLOR_WHITE_HALF, mockNeoPixelState[WARNING_ACTIVE_PLAYER_ZERO]);

    // Re-applying identical scale short-circuits and avoids redraw
    mockNeoPixelShowCount = WARNING_SHOW_COUNT_ZERO;
    lights->setBrightnessScale(WARNING_SCALE_HALF);
    lights->update(farkleCounts, WARNING_PLAYER_COUNT_FOUR, WARNING_ACTIVE_PLAYER_ZERO, true);
    TEST_ASSERT_EQUAL(WARNING_SHOW_COUNT_ZERO, mockNeoPixelShowCount);

    // Alternate/pain mode scales full brightness (255 -> 128 at 0.5x) and invalidates update cache
    unsigned long offset = WARNING_MS_PERIOD - (millis() % WARNING_MS_PERIOD);
    advance_millis(offset); // Align to t=0ms (Red phase)
    lights->alternate(WARNING_ACTIVE_PLAYER_ZERO, WARNING_PLAYER_COUNT_FOUR);
    TEST_ASSERT_EQUAL_HEX32(WARNING_COLOR_RED_PAIN_HALF, mockNeoPixelState[WARNING_ACTIVE_PLAYER_ZERO]);

    mockNeoPixelShowCount = WARNING_SHOW_COUNT_ZERO;
    lights->update(farkleCounts, WARNING_PLAYER_COUNT_FOUR, WARNING_ACTIVE_PLAYER_ZERO, true);
    TEST_ASSERT_EQUAL(WARNING_SHOW_COUNT_ONE, mockNeoPixelShowCount);
    TEST_ASSERT_EQUAL_HEX32(WARNING_COLOR_WHITE_HALF, mockNeoPixelState[WARNING_ACTIVE_PLAYER_ZERO]);

    // Tiny positive scale clamps non-zero brightness to at least 1 for both modes
    lights->setBrightnessScale(WARNING_SCALE_TINY);
    lights->update(farkleCounts, WARNING_PLAYER_COUNT_FOUR, WARNING_ACTIVE_PLAYER_ZERO, true);
    TEST_ASSERT_EQUAL_HEX32(WARNING_COLOR_WHITE_MIN, mockNeoPixelState[WARNING_ACTIVE_PLAYER_ZERO]);

    lights->alternate(WARNING_ACTIVE_PLAYER_ZERO, WARNING_PLAYER_COUNT_FOUR);
    TEST_ASSERT_EQUAL_HEX32(WARNING_COLOR_RED_PAIN_MIN, mockNeoPixelState[WARNING_ACTIVE_PLAYER_ZERO]);

    // Zero and negative scales clamp to off (0)
    lights->setBrightnessScale(WARNING_SCALE_ZERO);
    lights->update(farkleCounts, WARNING_PLAYER_COUNT_FOUR, WARNING_ACTIVE_PLAYER_ZERO, true);
    TEST_ASSERT_EQUAL_HEX32(WARNING_COLOR_WHITE_ZERO, mockNeoPixelState[WARNING_ACTIVE_PLAYER_ZERO]);

    mockNeoPixelShowCount = WARNING_SHOW_COUNT_ZERO;
    lights->setBrightnessScale(WARNING_SCALE_NEGATIVE);
    lights->update(farkleCounts, WARNING_PLAYER_COUNT_FOUR, WARNING_ACTIVE_PLAYER_ZERO, true);
    TEST_ASSERT_EQUAL(WARNING_SHOW_COUNT_ZERO, mockNeoPixelShowCount);

    // Scale above 1.0 clamps to full standard brightness (128)
    lights->setBrightnessScale(WARNING_SCALE_OVER);
    lights->update(farkleCounts, WARNING_PLAYER_COUNT_FOUR, WARNING_ACTIVE_PLAYER_ZERO, true);
    TEST_ASSERT_EQUAL_HEX32(COLOR_WHITE_DIM, mockNeoPixelState[WARNING_ACTIVE_PLAYER_ZERO]);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_Update_SetsCorrectColorsAndBrightness);
    RUN_TEST(test_Update_NoBlinkingPlayer_AllSolid);
    RUN_TEST(test_BlinkLogic);
    RUN_TEST(test_Alternate_SmoothTransition);
    RUN_TEST(test_FarkleWarningLights_BrightnessScale);
    return UNITY_END();
}
