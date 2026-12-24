#include "test_ColorSelectionPhase.h"
#include "Game.h"
#include "GameConstants.h"
#include "phases/ColorSelectionPhase.h"
#include "../test_utils.h"
#include <unity.h>
#include "Arduino.h"

#define TEST_INDEX_ZERO 0
#define TEST_INDEX_MAX_COARSE (COLOR_WHEEL_COARSE_STEPS - 1)
#define TEST_INDEX_MAX_FINE (COLOR_WHEEL_FINE_STEPS - 1)
#define TEST_STEP_ONE 1
#define TEST_STEP_NEG_ONE -1
#define TEST_MULTI_TICK_FORWARD 35
#define TEST_MULTI_TICK_BACKWARD -35
#define TEST_FINE_ROTATE_UP 3
#define TEST_FINE_ROTATE_OVER_MAX 25
#define TEST_FINE_ROTATE_UNDER_MIN -25
#define TEST_WHITE_SENTINEL_HUE 0xFFFFu
#define TEST_ZERO_HUE 0u
#define TEST_MIN_FINE_OFFSET_FROM_ZERO (HUE_MAX_16BIT - (COLOR_WHEEL_FINE_MIDPOINT * COLOR_WHEEL_FINE_HUE_STEP))
#define TEST_EXPECTED_FINE_UP_OFFSET (TEST_FINE_ROTATE_UP * COLOR_WHEEL_FINE_HUE_STEP)

// Helper to enter ColorSelectionPhase via Startup -> TargetScore -> ColorSelection
static void setup_and_transition_to_color_selection(Game& game) {
    game.setup();
    simulateButtonPress(game, ButtonAction::SELECT); // Startup -> TargetScore
    simulateButtonPress(game, ButtonAction::SELECT); // TargetScore -> ColorSelection
    game.loop();
}

// Verifies onEnter() starts in Stage::COARSE on a valid random index (0..31), wraps on
// positive/negative/multi-tick encoder deltas, and renders "Starting Color" + displayColorWheelCoarse().
void test_ColorSelection_InitialRandomAndCoarseWrapping() {
    Game game;
    setup_and_transition_to_color_selection(game);

    ColorSelectionPhase* phase = game.getPhase<ColorSelectionPhase>();
    TEST_ASSERT_EQUAL_PTR(phase, game.currentPhase);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ColorSelectionPhase::Stage::COARSE), static_cast<int>(phase->getStage()));

    int initialIdx = phase->getCoarseIndex();
    TEST_ASSERT_GREATER_OR_EQUAL(TEST_INDEX_ZERO, initialIdx);
    TEST_ASSERT_LESS_OR_EQUAL(TEST_INDEX_MAX_COARSE, initialIdx);
    TEST_ASSERT_EQUAL_STRING("Starting Color", game.textDisplay.captured_colorSelectionTitle.c_str());
    TEST_ASSERT_EQUAL_UINT16(static_cast<uint16_t>(initialIdx * COLOR_WHEEL_COARSE_HUE_STEP), game.textDisplay.captured_colorSelectionHue);
    TEST_ASSERT_TRUE(game.grid.colorWheelCoarse_called);
    TEST_ASSERT_EQUAL_INT(initialIdx, game.grid.captured_coarseCursorIndex);

    // Multi-tick forward wrap (+35 == +3 mod 32)
    int expectedAfterForward = (initialIdx + TEST_MULTI_TICK_FORWARD) % COLOR_WHEEL_COARSE_STEPS;
    simulateRotation(game, TEST_MULTI_TICK_FORWARD);
    TEST_ASSERT_EQUAL_INT(expectedAfterForward, phase->getCoarseIndex());
    TEST_ASSERT_EQUAL_INT(expectedAfterForward, game.grid.captured_coarseCursorIndex);

    // Multi-tick backward wrap (-35 returns to initialIdx)
    simulateRotation(game, TEST_MULTI_TICK_BACKWARD);
    TEST_ASSERT_EQUAL_INT(initialIdx, phase->getCoarseIndex());

    // Wrap across 0 -> 31 -> 0
    simulateRotation(game, -initialIdx);
    TEST_ASSERT_EQUAL_INT(TEST_INDEX_ZERO, phase->getCoarseIndex());
    simulateRotation(game, TEST_STEP_NEG_ONE);
    TEST_ASSERT_EQUAL_INT(TEST_INDEX_MAX_COARSE, phase->getCoarseIndex());
    simulateRotation(game, TEST_STEP_ONE);
    TEST_ASSERT_EQUAL_INT(TEST_INDEX_ZERO, phase->getCoarseIndex());
}

// Verifies pressing FARKLE in Stage::COARSE skips Stage::FINE, commits coarse hue to
// state.prospectiveFirstHue, and transitions directly to PlayerSelectionPhase.
void test_ColorSelection_CoarseFarkleSkipsFine() {
    Game game;
    setup_and_transition_to_color_selection(game);

    ColorSelectionPhase* phase = game.getPhase<ColorSelectionPhase>();
    uint16_t expectedHue = phase->getCoarseHue();

    TEST_ASSERT_FALSE(game.state.prospectiveFirstHue.has_value());

    simulateButtonPress(game, ButtonAction::FARKLE);

    TEST_ASSERT_EQUAL_PTR(game.getPhase<PlayerSelectionPhase>(), game.currentPhase);
    TEST_ASSERT_TRUE(game.state.prospectiveFirstHue.has_value());
    TEST_ASSERT_EQUAL_UINT16(expectedHue, *game.state.prospectiveFirstHue);
    TEST_ASSERT_FALSE(game.grid.colorWheelFine_called);
}

// Verifies pressing CLEAR in Stage::COARSE returns to TargetScoreSelectionPhase
// without committing prospectiveFirstHue and clears the grid.
void test_ColorSelection_CoarseClearReturnsToTargetScore() {
    Game game;
    setup_and_transition_to_color_selection(game);

    game.grid.was_cleared = false;
    simulateButtonPress(game, ButtonAction::CLEAR);

    TEST_ASSERT_EQUAL_PTR(game.getPhase<TargetScoreSelectionPhase>(), game.currentPhase);
    TEST_ASSERT_FALSE(game.state.prospectiveFirstHue.has_value());
    TEST_ASSERT_EQUAL_STRING("Target Score", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_TRUE(game.grid.was_cleared);
}

// Verifies SELECT in COARSE enters FINE centered at midpoint (8), clamps rotation to 0..15,
// renders "Fine Tune Color" + displayColorWheelFine(), and commits fine hue on SELECT.
void test_ColorSelection_FineStage_Clamping_AndConfirm() {
    Game game;
    setup_and_transition_to_color_selection(game);

    ColorSelectionPhase* phase = game.getPhase<ColorSelectionPhase>();
    uint16_t coarseHue = phase->getCoarseHue();

    // Enter FINE stage
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_PTR(phase, game.currentPhase);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ColorSelectionPhase::Stage::FINE), static_cast<int>(phase->getStage()));
    TEST_ASSERT_EQUAL_INT(COLOR_WHEEL_FINE_MIDPOINT, phase->getFineIndex());
    TEST_ASSERT_EQUAL_UINT16(coarseHue, phase->getCurrentHue());
    TEST_ASSERT_EQUAL_STRING("Fine Tune Color", game.textDisplay.captured_colorSelectionTitle.c_str());
    TEST_ASSERT_EQUAL_UINT16(coarseHue, game.textDisplay.captured_colorSelectionHue);
    TEST_ASSERT_TRUE(game.grid.colorWheelFine_called);
    TEST_ASSERT_EQUAL_UINT16(coarseHue, game.grid.captured_fineCenterHue);
    TEST_ASSERT_EQUAL_INT(COLOR_WHEEL_FINE_MIDPOINT, game.grid.captured_fineCursorIndex);

    // Clamp at upper bound (15)
    simulateRotation(game, TEST_FINE_ROTATE_OVER_MAX);
    TEST_ASSERT_EQUAL_INT(TEST_INDEX_MAX_FINE, phase->getFineIndex());

    // Clamp at lower bound (0)
    simulateRotation(game, TEST_FINE_ROTATE_UNDER_MIN);
    TEST_ASSERT_EQUAL_INT(TEST_INDEX_ZERO, phase->getFineIndex());

    // Move to midpoint + 3
    simulateRotation(game, COLOR_WHEEL_FINE_MIDPOINT + TEST_FINE_ROTATE_UP);
    TEST_ASSERT_EQUAL_INT(COLOR_WHEEL_FINE_MIDPOINT + TEST_FINE_ROTATE_UP, phase->getFineIndex());
    uint16_t expectedFineHue = static_cast<uint16_t>((static_cast<uint32_t>(coarseHue) + TEST_EXPECTED_FINE_UP_OFFSET) % HUE_MAX_16BIT);
    TEST_ASSERT_EQUAL_UINT16(expectedFineHue, phase->getCurrentHue());

    // Confirm with SELECT -> PlayerSelectionPhase
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_PTR(game.getPhase<PlayerSelectionPhase>(), game.currentPhase);
    TEST_ASSERT_TRUE(game.state.prospectiveFirstHue.has_value());
    TEST_ASSERT_EQUAL_UINT16(expectedFineHue, *game.state.prospectiveFirstHue);
}

// Verifies pressing CLEAR in Stage::FINE returns to Stage::COARSE, preserving _coarseIndex
// without committing prospectiveFirstHue, and re-entering FINE resets _fineIndex to midpoint.
void test_ColorSelection_FineClearReturnsToCoarse() {
    Game game;
    setup_and_transition_to_color_selection(game);

    ColorSelectionPhase* phase = game.getPhase<ColorSelectionPhase>();
    int savedCoarseIndex = phase->getCoarseIndex();

    // Enter FINE and move cursor away from midpoint
    simulateButtonPress(game, ButtonAction::SELECT);
    simulateRotation(game, TEST_FINE_ROTATE_UP);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ColorSelectionPhase::Stage::FINE), static_cast<int>(phase->getStage()));

    // CLEAR backs out to COARSE preserving coarse index
    simulateButtonPress(game, ButtonAction::CLEAR);
    TEST_ASSERT_EQUAL_PTR(phase, game.currentPhase);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ColorSelectionPhase::Stage::COARSE), static_cast<int>(phase->getStage()));
    TEST_ASSERT_EQUAL_INT(savedCoarseIndex, phase->getCoarseIndex());
    TEST_ASSERT_FALSE(game.state.prospectiveFirstHue.has_value());
    TEST_ASSERT_EQUAL_STRING("Starting Color", game.textDisplay.captured_colorSelectionTitle.c_str());

    // Re-entering FINE resets _fineIndex to midpoint (8) matching the exact coarse hue
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ColorSelectionPhase::Stage::FINE), static_cast<int>(phase->getStage()));
    TEST_ASSERT_EQUAL_INT(COLOR_WHEEL_FINE_MIDPOINT, phase->getFineIndex());
    TEST_ASSERT_EQUAL_UINT16(phase->getCoarseHue(), phase->getCurrentHue());
}

// Verifies BANK is ignored in both COARSE and FINE stages, and FARKLE is ignored in Stage::FINE
// (does not commit prospectiveFirstHue or transition out of ColorSelectionPhase).
void test_ColorSelection_IgnoredButtons() {
    Game game;
    setup_and_transition_to_color_selection(game);

    ColorSelectionPhase* phase = game.getPhase<ColorSelectionPhase>();
    int initialCoarseIndex = phase->getCoarseIndex();

    // BANK in COARSE is a no-op
    simulateButtonPress(game, ButtonAction::BANK);
    TEST_ASSERT_EQUAL_PTR(phase, game.currentPhase);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ColorSelectionPhase::Stage::COARSE), static_cast<int>(phase->getStage()));
    TEST_ASSERT_EQUAL_INT(initialCoarseIndex, phase->getCoarseIndex());
    TEST_ASSERT_FALSE(game.state.prospectiveFirstHue.has_value());

    // Enter FINE
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ColorSelectionPhase::Stage::FINE), static_cast<int>(phase->getStage()));

    // BANK in FINE is a no-op
    simulateButtonPress(game, ButtonAction::BANK);
    TEST_ASSERT_EQUAL_PTR(phase, game.currentPhase);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ColorSelectionPhase::Stage::FINE), static_cast<int>(phase->getStage()));
    TEST_ASSERT_EQUAL_INT(COLOR_WHEEL_FINE_MIDPOINT, phase->getFineIndex());
    TEST_ASSERT_FALSE(game.state.prospectiveFirstHue.has_value());

    // FARKLE in FINE is a no-op
    simulateButtonPress(game, ButtonAction::FARKLE);
    TEST_ASSERT_EQUAL_PTR(phase, game.currentPhase);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ColorSelectionPhase::Stage::FINE), static_cast<int>(phase->getStage()));
    TEST_ASSERT_EQUAL_INT(COLOR_WHEEL_FINE_MIDPOINT, phase->getFineIndex());
    TEST_ASSERT_FALSE(game.state.prospectiveFirstHue.has_value());
}

// Verifies fine-tuning near hue 0 wraps cleanly modulo 65536 and never produces
// TextDisplayV2's 0xFFFF white sentinel across every coarse/fine combination.
void test_ColorSelection_HueWrapAndSentinelSafety() {
    Game game;
    setup_and_transition_to_color_selection(game);

    ColorSelectionPhase* phase = game.getPhase<ColorSelectionPhase>();

    // Navigate coarse cursor to index 0 (hue 0)
    simulateRotation(game, -phase->getCoarseIndex());
    TEST_ASSERT_EQUAL_INT(TEST_INDEX_ZERO, phase->getCoarseIndex());
    TEST_ASSERT_EQUAL_UINT16(TEST_ZERO_HUE, phase->getCoarseHue());

    // Enter FINE stage and step down to minimum index (0 -> -8 * 256 == -2048 mod 65536 == 63488)
    simulateButtonPress(game, ButtonAction::SELECT);
    simulateRotation(game, -COLOR_WHEEL_FINE_MIDPOINT);
    TEST_ASSERT_EQUAL_INT(TEST_INDEX_ZERO, phase->getFineIndex());
    TEST_ASSERT_EQUAL_UINT16(TEST_MIN_FINE_OFFSET_FROM_ZERO, phase->getCurrentHue());
    TEST_ASSERT_NOT_EQUAL(TEST_WHITE_SENTINEL_HUE, phase->getCurrentHue());

    // Sweep all 16 fine positions at coarse index 31 (highest coarse hue = 63488)
    simulateButtonPress(game, ButtonAction::CLEAR);
    simulateRotation(game, TEST_STEP_NEG_ONE);
    TEST_ASSERT_EQUAL_INT(TEST_INDEX_MAX_COARSE, phase->getCoarseIndex());
    simulateButtonPress(game, ButtonAction::SELECT);
    simulateRotation(game, -COLOR_WHEEL_FINE_MIDPOINT);
    for (int i = TEST_INDEX_ZERO; i < COLOR_WHEEL_FINE_STEPS; ++i) {
        TEST_ASSERT_NOT_EQUAL(TEST_WHITE_SENTINEL_HUE, phase->getCurrentHue());
        if (i < TEST_INDEX_MAX_FINE) {
            simulateRotation(game, TEST_STEP_ONE);
        }
    }
}

void run_color_selection_phase_tests() {
    RUN_TEST(test_ColorSelection_InitialRandomAndCoarseWrapping);
    RUN_TEST(test_ColorSelection_CoarseFarkleSkipsFine);
    RUN_TEST(test_ColorSelection_CoarseClearReturnsToTargetScore);
    RUN_TEST(test_ColorSelection_FineStage_Clamping_AndConfirm);
    RUN_TEST(test_ColorSelection_FineClearReturnsToCoarse);
    RUN_TEST(test_ColorSelection_IgnoredButtons);
    RUN_TEST(test_ColorSelection_HueWrapAndSentinelSafety);
}
