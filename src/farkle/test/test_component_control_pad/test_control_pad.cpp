#include <unity.h>
#include "ControlPad.h"
#include "Arduino.h"
#include "Input.h"

ControlPad* controlPad;

void setMockBusState(uint8_t state) {
    // Active low logic: 1 means LOW
    setMockPinState(CONTROL_PAD_BUS_0_PIN, (state & 0b001) ? LOW : HIGH);
    setMockPinState(CONTROL_PAD_BUS_1_PIN, (state & 0b010) ? LOW : HIGH);
    setMockPinState(CONTROL_PAD_BUS_2_PIN, (state & 0b100) ? LOW : HIGH);
}

void setUp(void) {
    resetMockPins();
    // Set default bus state to NONE (000, all HIGH)
    setMockBusState(0);
    setMockPinState(SELECT_PIN, HIGH);

    controlPad = new ControlPad();
    controlPad->begin(); // Added to initialize hardware/interrupts

    // Initial reads to set up steady states
    controlPad->read();
    advance_millis(DEBOUNCE_DELAY + 10);
    controlPad->read();
}

void tearDown(void) {
    delete controlPad;
}

#define BUS_STATE_NONE 0
#define BUS_STATE_CLEAR 1
#define BUS_STATE_FARKLE 2
#define BUS_STATE_BANK 4
#define BUS_STATE_UNDO 5
#define DEBOUNCE_JUST_UNDER_MS 49
#define DEBOUNCE_COMPLETE_DELTA_MS 2
#define DEBOUNCE_SETTLE_MS (DEBOUNCE_DELAY + 1)
#define CLEAR_SHORT_HOLD_MS 500
#define CLEAR_JUST_UNDER_HOLD_MS (CLEAR_HOLD_DURATION_MS - 1)
#define CLEAR_HOLD_EXTRA_MS 200
#define NO_ROTATION_DELTA 0

// Verifies that the 3-bit bus enforces the 50ms stability window before emitting CLEAR (on release) or FARKLE (on press).
void test_bus_stability_check(void) {
    // 1. Set Bus to CLEAR
    setMockBusState(BUS_STATE_CLEAR);

    // 2. Read immediately -> Should be NONE (unstable)
    GameInput input = controlPad->read();
    TEST_ASSERT_EQUAL(ButtonAction::NONE, input.action);

    // 3. Advance time by 49ms -> Still NONE
    advance_millis(DEBOUNCE_JUST_UNDER_MS);
    input = controlPad->read();
    TEST_ASSERT_EQUAL(ButtonAction::NONE, input.action);

    // 4. Advance time by 2ms (total 51ms) -> CLEAR is now armed (release-edge), emits NONE while held
    advance_millis(DEBOUNCE_COMPLETE_DELTA_MS);
    input = controlPad->read();
    TEST_ASSERT_EQUAL(ButtonAction::NONE, input.action);

    // 5. Release CLEAR -> debounce -> emits CLEAR on release edge
    setMockBusState(BUS_STATE_NONE);
    controlPad->read();
    advance_millis(DEBOUNCE_SETTLE_MS);
    input = controlPad->read();
    TEST_ASSERT_EQUAL(ButtonAction::CLEAR, input.action);

    // 6. Change Bus to FARKLE
    setMockBusState(BUS_STATE_FARKLE);

    // 7. Read immediately -> Should be NONE (unstable)
    input = controlPad->read();
    TEST_ASSERT_EQUAL(ButtonAction::NONE, input.action);

    // 8. Advance 51ms -> FARKLE fires on leading edge
    advance_millis(DEBOUNCE_SETTLE_MS);
    input = controlPad->read();
    TEST_ASSERT_EQUAL(ButtonAction::FARKLE, input.action);
}

void test_ghost_undo(void) {
    // Bank + Clear = UNDO (101 binary, decimal 5)
    setMockBusState(5);

    controlPad->read();
    advance_millis(DEBOUNCE_DELAY + 10);

    GameInput input = controlPad->read();
    TEST_ASSERT_EQUAL(ButtonAction::UNDO, input.action);
}

void test_input_priority(void) {
    // SELECT button active (LOW)
    setMockPinState(SELECT_PIN, LOW);

    // Set a bus action as well
    setMockBusState(4); // BANK

    // Trigger debounce logic
    controlPad->read();

    // Also trigger encoder interrupts to generate delta
    // Simulating a CW tick
    setMockPinState(ENCODER_PIN_A, LOW);
    triggerInterrupt(ENCODER_PIN_A);
    setMockPinState(ENCODER_PIN_B, LOW);
    triggerInterrupt(ENCODER_PIN_B);
    setMockPinState(ENCODER_PIN_A, HIGH);
    triggerInterrupt(ENCODER_PIN_A);
    setMockPinState(ENCODER_PIN_B, HIGH);
    triggerInterrupt(ENCODER_PIN_B);

    // Advance time for debounce of digital pin
    advance_millis(DEBOUNCE_DELAY + 1);

    GameInput input = controlPad->read();

    // Priority: SELECT takes precedence over BUS according to original logic map
    // Note: If you want BUS to take priority, you should adjust checkSelectInput / read order.
    // Currently, SELECT comes first.
    TEST_ASSERT_EQUAL(ButtonAction::SELECT, input.action);
    // Rotation suppressed (should be 0 because a button took priority)
    TEST_ASSERT_EQUAL(0, input.rotationDelta);
}

void test_no_auto_repeat(void) {
    // Press BANK (bus state 4)
    setMockBusState(4);
    // Debounce
    controlPad->read();
    advance_millis(DEBOUNCE_DELAY + 1);

    // First read: BANK
    GameInput input = controlPad->read();
    TEST_ASSERT_EQUAL(ButtonAction::BANK, input.action);

    // Second read: NONE (still held)
    input = controlPad->read();
    TEST_ASSERT_EQUAL(ButtonAction::NONE, input.action);

    // Release
    setMockBusState(0);
    // Debounce release
    controlPad->read();
    advance_millis(DEBOUNCE_DELAY + 1);
    controlPad->read(); // Process release state

    // Press again
    setMockBusState(4);
    controlPad->read();
    advance_millis(DEBOUNCE_DELAY + 1);
    input = controlPad->read();
    TEST_ASSERT_EQUAL(ButtonAction::BANK, input.action);
}

void test_encoder_accumulation(void) {
    // Simulate multiple CW ticks
    // Tick 1
    setMockPinState(ENCODER_PIN_A, LOW); triggerInterrupt(ENCODER_PIN_A);
    setMockPinState(ENCODER_PIN_B, LOW); triggerInterrupt(ENCODER_PIN_B);
    setMockPinState(ENCODER_PIN_A, HIGH); triggerInterrupt(ENCODER_PIN_A);
    setMockPinState(ENCODER_PIN_B, HIGH); triggerInterrupt(ENCODER_PIN_B);

    // Tick 2
    setMockPinState(ENCODER_PIN_A, LOW); triggerInterrupt(ENCODER_PIN_A);
    setMockPinState(ENCODER_PIN_B, LOW); triggerInterrupt(ENCODER_PIN_B);
    setMockPinState(ENCODER_PIN_A, HIGH); triggerInterrupt(ENCODER_PIN_A);
    setMockPinState(ENCODER_PIN_B, HIGH); triggerInterrupt(ENCODER_PIN_B);

    GameInput input = controlPad->read();

    // Should have accumulated delta (e.g. 2 or -2 depending on direction logic)
    // We just check it's not 0 and magnitude > 0
    TEST_ASSERT_NOT_EQUAL(0, input.rotationDelta);

    // Reset check
    input = controlPad->read();
    TEST_ASSERT_EQUAL(0, input.rotationDelta);
}

// Verifies that holding CLEAR for < 2000ms emits NONE while held (suppressing rotation)
// and emits ButtonAction::CLEAR once when released back to NONE.
void test_clear_short_press_fires_on_release(void) {
    setMockBusState(BUS_STATE_CLEAR);
    controlPad->read();
    advance_millis(DEBOUNCE_SETTLE_MS);
    GameInput input = controlPad->read();
    TEST_ASSERT_EQUAL(ButtonAction::NONE, input.action);

    // Generate a CW encoder tick while CLEAR is held
    setMockPinState(ENCODER_PIN_A, LOW); triggerInterrupt(ENCODER_PIN_A);
    setMockPinState(ENCODER_PIN_B, LOW); triggerInterrupt(ENCODER_PIN_B);
    setMockPinState(ENCODER_PIN_A, HIGH); triggerInterrupt(ENCODER_PIN_A);
    setMockPinState(ENCODER_PIN_B, HIGH); triggerInterrupt(ENCODER_PIN_B);

    advance_millis(CLEAR_SHORT_HOLD_MS);
    input = controlPad->read();
    TEST_ASSERT_EQUAL(ButtonAction::NONE, input.action);
    TEST_ASSERT_EQUAL(NO_ROTATION_DELTA, input.rotationDelta);

    // Release CLEAR -> fires once on release edge
    setMockBusState(BUS_STATE_NONE);
    controlPad->read();
    advance_millis(DEBOUNCE_SETTLE_MS);
    input = controlPad->read();
    TEST_ASSERT_EQUAL(ButtonAction::CLEAR, input.action);

    // Next frame returns to NONE
    input = controlPad->read();
    TEST_ASSERT_EQUAL(ButtonAction::NONE, input.action);
}

// Verifies that holding CLEAR for >= 2000ms emits MAIN_MENU immediately at the threshold
// exactly once and suppresses short CLEAR on subsequent release.
void test_clear_long_hold_fires_main_menu(void) {
    setMockBusState(BUS_STATE_CLEAR);
    controlPad->read();
    advance_millis(DEBOUNCE_SETTLE_MS);
    TEST_ASSERT_EQUAL(ButtonAction::NONE, controlPad->read().action);

    // Just under threshold -> still NONE
    advance_millis(CLEAR_JUST_UNDER_HOLD_MS);
    TEST_ASSERT_EQUAL(ButtonAction::NONE, controlPad->read().action);

    // Reach threshold -> MAIN_MENU fires immediately
    advance_millis(1);
    TEST_ASSERT_EQUAL(ButtonAction::MAIN_MENU, controlPad->read().action);

    // Staying held -> does not repeat
    advance_millis(CLEAR_HOLD_EXTRA_MS);
    TEST_ASSERT_EQUAL(ButtonAction::NONE, controlPad->read().action);

    // Releasing after hold -> does NOT fire short CLEAR
    setMockBusState(BUS_STATE_NONE);
    controlPad->read();
    advance_millis(DEBOUNCE_SETTLE_MS);
    TEST_ASSERT_EQUAL(ButtonAction::NONE, controlPad->read().action);
}

// Verifies that transitioning CLEAR -> UNDO cancels the pending short CLEAR, and
// transitioning UNDO -> CLEAR -> NONE (lifting BANK slightly before CLEAR) emits no stray CLEAR.
void test_clear_undo_chord_cancels_spurious_clear(void) {
    // Start pressing CLEAR slightly before BANK
    setMockBusState(BUS_STATE_CLEAR);
    controlPad->read();
    advance_millis(DEBOUNCE_SETTLE_MS);
    TEST_ASSERT_EQUAL(ButtonAction::NONE, controlPad->read().action);

    // Complete UNDO chord (BANK + CLEAR)
    setMockBusState(BUS_STATE_UNDO);
    controlPad->read();
    advance_millis(DEBOUNCE_SETTLE_MS);
    TEST_ASSERT_EQUAL(ButtonAction::UNDO, controlPad->read().action);

    // Lift BANK slightly before CLEAR -> bus briefly settles at CLEAR
    setMockBusState(BUS_STATE_CLEAR);
    controlPad->read();
    advance_millis(DEBOUNCE_SETTLE_MS);
    TEST_ASSERT_EQUAL(ButtonAction::NONE, controlPad->read().action);

    // Release CLEAR -> must NOT emit stray CLEAR
    setMockBusState(BUS_STATE_NONE);
    controlPad->read();
    advance_millis(DEBOUNCE_SETTLE_MS);
    TEST_ASSERT_EQUAL(ButtonAction::NONE, controlPad->read().action);
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_bus_stability_check);
    RUN_TEST(test_ghost_undo);
    RUN_TEST(test_input_priority);
    RUN_TEST(test_no_auto_repeat);
    RUN_TEST(test_encoder_accumulation);
    RUN_TEST(test_clear_short_press_fires_on_release);
    RUN_TEST(test_clear_long_hold_fires_main_menu);
    RUN_TEST(test_clear_undo_chord_cancels_spurious_clear);
    return UNITY_END();
}
