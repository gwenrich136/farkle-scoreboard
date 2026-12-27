#include "test_TargetScoreSelectionPhase.h"
#include "Game.h"
#include "../test_utils.h"
#include <unity.h>
#include "Arduino.h"

// Helper function to setup game and transition to TargetScoreSelectionPhase
void setup_and_transition_to_target_score_selection(Game& game) {
    game.setup();
    simulateButtonPress(game, ButtonAction::SELECT); // Transition from StartupPhase
    game.loop();
}

// Verifies that the phase starts with the default target score (10,000).
void test_TargetScoreSelection_InitialState() {
    Game game;
    setup_and_transition_to_target_score_selection(game);

    // Should be in TargetScoreSelectionPhase
    TEST_ASSERT_EQUAL_STRING("Target Score", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_STRING("10,000", game.textDisplay.captured_item.c_str());
    TEST_ASSERT_EQUAL_INT(10000, game.state.targetScore);
}

// Verifies that rotation increments and decrements the target score correctly.
void test_TargetScoreSelection_Adjustment() {
    Game game;
    setup_and_transition_to_target_score_selection(game);

    // Increment (1 click = 1000)
    simulateRotation(game, 1);
    TEST_ASSERT_EQUAL_INT(11000, game.state.targetScore);
    TEST_ASSERT_EQUAL_STRING("11,000", game.textDisplay.captured_item.c_str());

    // Decrement (1 click = 1000)
    simulateRotation(game, -1);
    TEST_ASSERT_EQUAL_INT(10000, game.state.targetScore);
    TEST_ASSERT_EQUAL_STRING("10,000", game.textDisplay.captured_item.c_str());
}

// Verifies that the target score is clamped between 1,000 and 20,000.
void test_TargetScoreSelection_Clamping() {
    Game game;
    setup_and_transition_to_target_score_selection(game);

    // Test Lower Bound
    // Start at 10,000. Go down 15,000 (15 clicks).
    // Wait, 15 clicks * 1000 = 15000. 10000 - 15000 = -5000 -> clamped to 1000?
    // Let's do 9 clicks to get to 1000.
    for (int i = 0; i < 9; ++i) {
        simulateRotation(game, -1);
    }
    TEST_ASSERT_EQUAL_INT(1000, game.state.targetScore);
    TEST_ASSERT_EQUAL_STRING("1,000", game.textDisplay.captured_item.c_str());

    // Try to go below
    simulateRotation(game, -1);
    TEST_ASSERT_EQUAL_INT(1000, game.state.targetScore);

    // Test Upper Bound
    // Start at 1000. Go up 19 clicks -> 20000.
    for (int i = 0; i < 25; ++i) {
        simulateRotation(game, 1);
    }
    // Should be clamped at 20000
    TEST_ASSERT_EQUAL_INT(20000, game.state.targetScore);
    TEST_ASSERT_EQUAL_STRING("20,000", game.textDisplay.captured_item.c_str());

    // Try to go above
    simulateRotation(game, 1);
    TEST_ASSERT_EQUAL_INT(20000, game.state.targetScore);
}

// Verifies that pressing SELECT transitions to ColorSelectionPhase, and BANK/FARKLE do not.
void test_TargetScoreSelection_Transition() {
    Game game;
    setup_and_transition_to_target_score_selection(game);

    // Change score to 5000
    for (int i = 0; i < 5; ++i) {
        simulateRotation(game, -1);
    }
    TEST_ASSERT_EQUAL_INT(5000, game.state.targetScore);

    // Transition with BANK should do nothing
    simulateButtonPress(game, ButtonAction::BANK);
    TEST_ASSERT_EQUAL_STRING("Target Score", game.textDisplay.captured_title.c_str());

    // Transition with FARKLE should do nothing
    simulateButtonPress(game, ButtonAction::FARKLE);
    TEST_ASSERT_EQUAL_STRING("Target Score", game.textDisplay.captured_title.c_str());

    // Transition with SELECT
    simulateButtonPress(game, ButtonAction::SELECT);

    // Should be in ColorSelectionPhase
    TEST_ASSERT_EQUAL_PTR(game.getPhase<ColorSelectionPhase>(), game.currentPhase);
    TEST_ASSERT_EQUAL_STRING("Starting Color", game.textDisplay.captured_colorSelectionTitle.c_str());
    TEST_ASSERT_TRUE(game.grid.colorWheelCoarse_called);
}

#define TARGET_SCORE_DECREMENT_CLICKS 5
#define TARGET_SCORE_MODIFIED 5000

// Verifies that pressing CLEAR resets the modified target score to default and returns to StartupPhase.
void test_TargetScoreSelection_ClearReturnsToStartup() {
    Game game;
    setup_and_transition_to_target_score_selection(game);

    for (int i = 0; i < TARGET_SCORE_DECREMENT_CLICKS; ++i) {
        simulateRotation(game, -1);
    }
    TEST_ASSERT_EQUAL_INT(TARGET_SCORE_MODIFIED, game.state.targetScore);

    simulateButtonPress(game, ButtonAction::CLEAR);

    TEST_ASSERT_EQUAL_PTR(game.getPhase<StartupPhase>(), game.currentPhase);
    TEST_ASSERT_EQUAL_INT(DEFAULT_TARGET_SCORE, game.state.targetScore);
    TEST_ASSERT_EQUAL_STRING("Farkle!", game.textDisplay.captured_title.c_str());
}

void run_target_score_selection_phase_tests() {
    RUN_TEST(test_TargetScoreSelection_InitialState);
    RUN_TEST(test_TargetScoreSelection_Adjustment);
    RUN_TEST(test_TargetScoreSelection_Clamping);
    RUN_TEST(test_TargetScoreSelection_Transition);
    RUN_TEST(test_TargetScoreSelection_ClearReturnsToStartup);
}
