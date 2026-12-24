#include "test_SettingsPhases.h"
#include "Game.h"
#include "../test_utils.h"
#include <unity.h>

#define SETTINGS_TEST_STEP_FORWARD 1
#define SETTINGS_TEST_STEP_BACKWARD -1
#define SETTINGS_TEST_STEP_MULTI_FORWARD 2
#define SETTINGS_TEST_STEP_MULTI_BACKWARD -2
#define SETTINGS_TEST_STEPS_EXCEED_MAX 20
#define SETTINGS_TEST_STEPS_EXCEED_MIN -20
#define SETTINGS_TEST_VOLUME_DEFAULT 7
#define SETTINGS_TEST_VOLUME_MIN 1
#define SETTINGS_TEST_DF_VOLUME_DEFAULT 19
#define SETTINGS_TEST_DF_VOLUME_MIN 3
#define SETTINGS_TEST_DF_VOLUME_MAX 30
#define SETTINGS_TEST_BRIGHTNESS_DEFAULT 11
#define SETTINGS_TEST_BRIGHTNESS_MID 6
#define SETTINGS_TEST_BRIGHTNESS_STEP_DOWN -5
#define SETTINGS_TEST_BRIGHTNESS_SCALE_FULL 1.0f
#define SETTINGS_TEST_BRIGHTNESS_SCALE_MIN (1.0f / static_cast<float>(SETTINGS_BRIGHTNESS_MAX))
#define SETTINGS_TEST_BRIGHTNESS_SCALE_MID (6.0f / static_cast<float>(SETTINGS_BRIGHTNESS_MAX))
#define SETTINGS_TEST_FLOAT_TOLERANCE 0.001f
#define SETTINGS_TEST_SAVE_COUNT_ZERO 0
#define SETTINGS_TEST_SAVE_COUNT_ONE 1
#define SETTINGS_TEST_TARGET_SCORE 10000
#define SETTINGS_TEST_INITIAL_SCORE 2000
#define SETTINGS_TEST_AT_RISK_SCORE 1000
#define SETTINGS_TEST_DT_1000MS 1000
#define SETTINGS_TEST_DT_PAIN_5000MS 5000
#define SETTINGS_TEST_DT_400MS 400
#define SETTINGS_TEST_BANKED_SLOW_AFTER_1S 250
#define SETTINGS_TEST_BANKED_NORMAL_AFTER_1S 500
#define SETTINGS_TEST_BANKED_FAST_AFTER_1S 750
#define SETTINGS_TEST_BANK_AT_RISK_SLOW_AFTER_1S 750
#define SETTINGS_TEST_BANK_AT_RISK_NORMAL_AFTER_1S 500
#define SETTINGS_TEST_BANK_AT_RISK_FAST_AFTER_1S 250
#define SETTINGS_TEST_FARKLE_AT_RISK_SLOW_AFTER_400MS 800
#define SETTINGS_TEST_FARKLE_AT_RISK_NORMAL_AFTER_400MS 600
#define SETTINGS_TEST_FARKLE_AT_RISK_FAST_AFTER_400MS 400
#define SETTINGS_TEST_PENALTY_NEGATIVE_AMOUNT -1000
#define SETTINGS_TEST_PENALTY_AT_RISK_SLOW_AFTER_400MS -800
#define SETTINGS_TEST_PENALTY_AT_RISK_NORMAL_AFTER_400MS -600
#define SETTINGS_TEST_PENALTY_AT_RISK_FAST_AFTER_400MS -400
#define SETTINGS_TEST_PENALTY_SCORE_SLOW_AFTER_400MS 1800
#define SETTINGS_TEST_PENALTY_SCORE_NORMAL_AFTER_400MS 1600
#define SETTINGS_TEST_PENALTY_SCORE_FAST_AFTER_400MS 1400
#define SETTINGS_TEST_CUSTOM_VOLUME 9
#define SETTINGS_TEST_CUSTOM_BRIGHTNESS 5
#define SETTINGS_TEST_CUSTOM_BRIGHTNESS_SCALE (5.0f / static_cast<float>(SETTINGS_BRIGHTNESS_MAX))
#define SETTINGS_TEST_ONE_PLAYER 1
#define SETTINGS_TEST_TWO_FARKLES 2
#define SETTINGS_TEST_EOT_WAIT_4990MS 4990
#define SETTINGS_TEST_EOT_WAIT_20MS 20
#define SETTINGS_TEST_FARKLE_LIGHTS_OFF_STATE 0
#define SETTINGS_TEST_FARKLE_LIGHTS_SENTINEL_STATE 99
#define SETTINGS_TEST_DF_VOLUME_CUSTOM 25 // (9 * 30 + 5) / 11 = 25
#define SETTINGS_TEST_SPEED_CASE_COUNT 3

// Helper to enter SettingsMenuPhase from StartupPhase (no active game).
static void enterSettingsMenu(Game& game) {
    game.getMemoryCard().mock_hasActiveGame_result = false;
    game.setup();
    simulateRotation(game, SETTINGS_TEST_STEP_FORWARD); // New Game -> Settings
    simulateButtonPress(game, ButtonAction::SELECT);
}

// Verifies cycling through all 4 SettingsMenuPhase options (including multi-tick deltas),
// entering each editor, preserving cursor on return, and resetting cursor on "Back" and CLEAR exits.
void test_SettingsMenuPhase_Navigation_AndExit() {
    Game game;
    enterSettingsMenu(game);

    TEST_ASSERT_EQUAL_STRING("Settings", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_STRING("Volume", game.textDisplay.captured_item.c_str());

    // Enter Brightness and return via CLEAR -> cursor stays on Brightness
    simulateRotation(game, SETTINGS_TEST_STEP_FORWARD);
    TEST_ASSERT_EQUAL_STRING("Brightness", game.textDisplay.captured_item.c_str());
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_STRING("Brightness", game.textDisplay.captured_title.c_str());
    simulateButtonPress(game, ButtonAction::CLEAR);
    TEST_ASSERT_EQUAL_STRING("Settings", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_STRING("Brightness", game.textDisplay.captured_item.c_str());

    // Advance to Anim Speed, enter and exit -> cursor stays on Anim Speed
    simulateRotation(game, SETTINGS_TEST_STEP_FORWARD);
    TEST_ASSERT_EQUAL_STRING("Anim Speed", game.textDisplay.captured_item.c_str());
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_STRING("Anim Speed", game.textDisplay.captured_title.c_str());
    simulateButtonPress(game, ButtonAction::CLEAR);
    TEST_ASSERT_EQUAL_STRING("Settings", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_STRING("Anim Speed", game.textDisplay.captured_item.c_str());

    // Multi-tick rotation wraps cleanly (Anim Speed -> Back -> Volume)
    simulateRotation(game, SETTINGS_TEST_STEP_MULTI_FORWARD);
    TEST_ASSERT_EQUAL_STRING("Volume", game.textDisplay.captured_item.c_str());

    // Multi-tick backward rotation wraps cleanly (Volume -> Back -> Anim Speed)
    simulateRotation(game, SETTINGS_TEST_STEP_MULTI_BACKWARD);
    TEST_ASSERT_EQUAL_STRING("Anim Speed", game.textDisplay.captured_item.c_str());

    // Advance to Back and exit via SELECT -> cursor resets to Volume
    simulateRotation(game, SETTINGS_TEST_STEP_FORWARD);
    TEST_ASSERT_EQUAL_STRING("Back", game.textDisplay.captured_item.c_str());
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_STRING("Farkle!", game.textDisplay.captured_title.c_str());

    // Re-enter Settings -> cursor must be reset to Volume
    simulateRotation(game, SETTINGS_TEST_STEP_FORWARD);
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_STRING("Volume", game.textDisplay.captured_item.c_str());

    // Move away from Volume and exit via CLEAR shortcut -> cursor must reset to Volume
    simulateRotation(game, SETTINGS_TEST_STEP_FORWARD);
    TEST_ASSERT_EQUAL_STRING("Brightness", game.textDisplay.captured_item.c_str());
    simulateButtonPress(game, ButtonAction::CLEAR);
    TEST_ASSERT_EQUAL_STRING("Farkle!", game.textDisplay.captured_title.c_str());

    simulateRotation(game, SETTINGS_TEST_STEP_FORWARD);
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_STRING("Volume", game.textDisplay.captured_item.c_str());
}

// Verifies volume clamps to 1-11 (no wrap), clears the grid, plays SFX_BANKING at the scaled
// DFPlayer volume on each change, skips saveSettings() when unchanged, and saves/stops on SELECT.
void test_VolumeSettingsPhase_Clamping_Preview_AndSave() {
    Game game;
    enterSettingsMenu(game);
    game.grid.was_cleared = false;
    simulateButtonPress(game, ButtonAction::SELECT); // Enter Volume

    TEST_ASSERT_EQUAL_STRING("Volume", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_STRING("7", game.textDisplay.captured_item.c_str());
    TEST_ASSERT_TRUE(game.grid.was_cleared);

    // SELECT without changing value skips redundant SD save
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_STRING("Settings", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_INT(SETTINGS_TEST_SAVE_COUNT_ZERO, game.getMemoryCard().mock_saveSettings_call_count);

    // Re-enter Volume and exceed upper bound -> clamped to 11, plays SFX_BANKING at volume 30
    simulateButtonPress(game, ButtonAction::SELECT);
    game.soundPlayer.play_called = false;
    simulateRotation(game, SETTINGS_TEST_STEPS_EXCEED_MAX);
    TEST_ASSERT_EQUAL_STRING("11", game.textDisplay.captured_item.c_str());
    TEST_ASSERT_TRUE(game.soundPlayer.play_called);
    TEST_ASSERT_EQUAL_INT(SFX_BANKING, game.soundPlayer.last_played_effect);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_TEST_DF_VOLUME_MAX, game.soundPlayer.captured_volume);

    // Further upward rotation at max must not re-trigger preview SFX
    game.soundPlayer.play_called = false;
    simulateRotation(game, SETTINGS_TEST_STEP_FORWARD);
    TEST_ASSERT_EQUAL_STRING("11", game.textDisplay.captured_item.c_str());
    TEST_ASSERT_FALSE(game.soundPlayer.play_called);

    // Exceed lower bound -> clamped to 1, plays SFX_BANKING at volume 3
    simulateRotation(game, SETTINGS_TEST_STEPS_EXCEED_MIN);
    TEST_ASSERT_EQUAL_STRING("1", game.textDisplay.captured_item.c_str());
    TEST_ASSERT_TRUE(game.soundPlayer.play_called);
    TEST_ASSERT_EQUAL_INT(SFX_BANKING, game.soundPlayer.last_played_effect);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_TEST_DF_VOLUME_MIN, game.soundPlayer.captured_volume);

    // Save on SELECT -> persists, stops SFX_BANKING, returns to SettingsMenuPhase
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_STRING("Settings", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_TEST_VOLUME_MIN, game.state.settings.volume);
    TEST_ASSERT_TRUE(game.getMemoryCard().mock_saveSettings_called);
    TEST_ASSERT_EQUAL_INT(SETTINGS_TEST_SAVE_COUNT_ONE, game.getMemoryCard().mock_saveSettings_call_count);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_TEST_VOLUME_MIN, game.getMemoryCard().mock_saved_settings.volume);
    TEST_ASSERT_TRUE(game.soundPlayer.stop_called);
}

// Verifies CLEAR in VolumeSettingsPhase discards pending edits, reverts only SoundPlayer volume
// (without touching display brightness), stops SFX_BANKING, skips saveSettings(), and returns.
void test_VolumeSettingsPhase_CancelReverts() {
    Game game;
    enterSettingsMenu(game);
    simulateButtonPress(game, ButtonAction::SELECT); // Enter Volume

    // CLEAR without prior rotation skips saveSettings()
    simulateButtonPress(game, ButtonAction::CLEAR);
    TEST_ASSERT_EQUAL_STRING("Settings", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_INT(SETTINGS_TEST_SAVE_COUNT_ZERO, game.getMemoryCard().mock_saveSettings_call_count);

    // Re-enter, rotate, then cancel -> reverts volume without redundantly poking ScoreDisplay brightness
    simulateButtonPress(game, ButtonAction::SELECT);
    simulateRotation(game, SETTINGS_TEST_STEPS_EXCEED_MAX);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_TEST_DF_VOLUME_MAX, game.soundPlayer.captured_volume);

    game.scoreDisplay.setBrightnessScale_called = false;
    simulateButtonPress(game, ButtonAction::CLEAR);
    TEST_ASSERT_EQUAL_STRING("Settings", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_TEST_VOLUME_DEFAULT, game.state.settings.volume);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_TEST_DF_VOLUME_DEFAULT, game.soundPlayer.captured_volume);
    TEST_ASSERT_FALSE(game.scoreDisplay.setBrightnessScale_called);
    TEST_ASSERT_TRUE(game.soundPlayer.stop_called);
    TEST_ASSERT_EQUAL_INT(SETTINGS_TEST_SAVE_COUNT_ZERO, game.getMemoryCard().mock_saveSettings_call_count);
}

// Verifies brightness clamps to 1-11, drives live grid preview and scaled ScoreDisplay intensity
// while keeping secondary displays cleared and FarkleWarningLights off, skips unchanged saves,
// and applies saved brightness across all 3 lighting components without sending DFPlayer volume.
void test_BrightnessSettingsPhase_Clamping_Preview_AndSave() {
    Game game;
    enterSettingsMenu(game);
    simulateRotation(game, SETTINGS_TEST_STEP_FORWARD); // Brightness

    // Set non-zero sentinel so verifying farkle_state(0) is not vacuous
    game.farkleLights.captured_state = SETTINGS_TEST_FARKLE_LIGHTS_SENTINEL_STATE;
    simulateButtonPress(game, ButtonAction::SELECT);

    TEST_ASSERT_EQUAL_STRING("Brightness", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_STRING("11", game.textDisplay.captured_item.c_str());
    TEST_ASSERT_TRUE(game.grid.brightnessPreview_called);
    TEST_ASSERT_TRUE(game.grid.is_showing_brightness_preview);
    TEST_ASSERT_TRUE(game.scoreDisplay.cleared_displays[ScoreDisplay::DisplayType::AT_RISK_SCORE]);
    TEST_ASSERT_TRUE(game.scoreDisplay.cleared_displays[ScoreDisplay::DisplayType::CURRENT_PLAYER_SCORE]);
    TEST_ASSERT_EQUAL_INT(SETTINGS_TEST_TARGET_SCORE, game.scoreDisplay.captured_numbers[ScoreDisplay::DisplayType::COMPETITION_SCORE]);
    TEST_ASSERT_EQUAL_INT(SETTINGS_TEST_FARKLE_LIGHTS_OFF_STATE, game.farkleLights.captured_state);
    TEST_ASSERT_FLOAT_WITHIN(SETTINGS_TEST_FLOAT_TOLERANCE, SETTINGS_TEST_BRIGHTNESS_SCALE_FULL, game.scoreDisplay.captured_brightnessScale);

    // SELECT without changing value skips saveSettings() and avoids redundant UART setVolume()
    game.soundPlayer.set_volume_called = false;
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_STRING("Settings", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_INT(SETTINGS_TEST_SAVE_COUNT_ZERO, game.getMemoryCard().mock_saveSettings_call_count);
    TEST_ASSERT_FALSE(game.soundPlayer.set_volume_called);

    // Re-enter Brightness and lower beyond min -> clamped to 1
    simulateButtonPress(game, ButtonAction::SELECT);
    simulateRotation(game, SETTINGS_TEST_STEPS_EXCEED_MIN);
    TEST_ASSERT_EQUAL_STRING("1", game.textDisplay.captured_item.c_str());
    TEST_ASSERT_FLOAT_WITHIN(SETTINGS_TEST_FLOAT_TOLERANCE, SETTINGS_TEST_BRIGHTNESS_SCALE_MIN, game.scoreDisplay.captured_brightnessScale);
    TEST_ASSERT_FLOAT_WITHIN(SETTINGS_TEST_FLOAT_TOLERANCE, SETTINGS_TEST_BRIGHTNESS_SCALE_MIN, game.grid.captured_brightnessScale);
    TEST_ASSERT_FLOAT_WITHIN(SETTINGS_TEST_FLOAT_TOLERANCE, SETTINGS_TEST_BRIGHTNESS_SCALE_MIN, game.farkleLights.captured_brightnessScale);

    // Raise beyond max -> clamped to 11
    simulateRotation(game, SETTINGS_TEST_STEPS_EXCEED_MAX);
    TEST_ASSERT_EQUAL_STRING("11", game.textDisplay.captured_item.c_str());

    // Step down to 6 and save
    simulateRotation(game, SETTINGS_TEST_BRIGHTNESS_STEP_DOWN);
    TEST_ASSERT_EQUAL_STRING("6", game.textDisplay.captured_item.c_str());
    game.soundPlayer.set_volume_called = false;
    simulateButtonPress(game, ButtonAction::SELECT);

    TEST_ASSERT_EQUAL_STRING("Settings", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_FALSE(game.grid.is_showing_brightness_preview);
    TEST_ASSERT_FALSE(game.soundPlayer.set_volume_called);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_TEST_BRIGHTNESS_MID, game.state.settings.brightness);
    TEST_ASSERT_FLOAT_WITHIN(SETTINGS_TEST_FLOAT_TOLERANCE, SETTINGS_TEST_BRIGHTNESS_SCALE_MID, game.scoreDisplay.captured_brightnessScale);
    TEST_ASSERT_FLOAT_WITHIN(SETTINGS_TEST_FLOAT_TOLERANCE, SETTINGS_TEST_BRIGHTNESS_SCALE_MID, game.grid.captured_brightnessScale);
    TEST_ASSERT_FLOAT_WITHIN(SETTINGS_TEST_FLOAT_TOLERANCE, SETTINGS_TEST_BRIGHTNESS_SCALE_MID, game.farkleLights.captured_brightnessScale);
    TEST_ASSERT_TRUE(game.getMemoryCard().mock_saveSettings_called);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_TEST_BRIGHTNESS_MID, game.getMemoryCard().mock_saved_settings.brightness);
}

// Verifies CLEAR in BrightnessSettingsPhase restores saved brightness scale across all lighting
// components without calling setVolume(), skips saveSettings(), and clears preview on return.
void test_BrightnessSettingsPhase_CancelReverts() {
    Game game;
    enterSettingsMenu(game);
    simulateRotation(game, SETTINGS_TEST_STEP_FORWARD); // Brightness
    simulateButtonPress(game, ButtonAction::SELECT);

    simulateRotation(game, SETTINGS_TEST_STEPS_EXCEED_MIN);
    TEST_ASSERT_FLOAT_WITHIN(SETTINGS_TEST_FLOAT_TOLERANCE, SETTINGS_TEST_BRIGHTNESS_SCALE_MIN, game.scoreDisplay.captured_brightnessScale);

    game.soundPlayer.set_volume_called = false;
    simulateButtonPress(game, ButtonAction::CLEAR);
    TEST_ASSERT_EQUAL_STRING("Settings", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_FALSE(game.grid.is_showing_brightness_preview);
    TEST_ASSERT_FALSE(game.soundPlayer.set_volume_called);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_TEST_BRIGHTNESS_DEFAULT, game.state.settings.brightness);
    TEST_ASSERT_FLOAT_WITHIN(SETTINGS_TEST_FLOAT_TOLERANCE, SETTINGS_TEST_BRIGHTNESS_SCALE_FULL, game.scoreDisplay.captured_brightnessScale);
    TEST_ASSERT_FLOAT_WITHIN(SETTINGS_TEST_FLOAT_TOLERANCE, SETTINGS_TEST_BRIGHTNESS_SCALE_FULL, game.grid.captured_brightnessScale);
    TEST_ASSERT_FLOAT_WITHIN(SETTINGS_TEST_FLOAT_TOLERANCE, SETTINGS_TEST_BRIGHTNESS_SCALE_FULL, game.farkleLights.captured_brightnessScale);
    TEST_ASSERT_EQUAL_INT(SETTINGS_TEST_SAVE_COUNT_ZERO, game.getMemoryCard().mock_saveSettings_call_count);
}

// Verifies clamping across "Slow", "Normal", "Fast" (no wrap), cleared grid (no preview),
// skipping saveSettings() when unchanged, saving on SELECT, and discarding on CLEAR.
void test_AnimSpeedSettingsPhase_Options_SaveAndCancel() {
    Game game;
    enterSettingsMenu(game);
    simulateRotation(game, SETTINGS_TEST_STEP_FORWARD); // Brightness
    simulateRotation(game, SETTINGS_TEST_STEP_FORWARD); // Anim Speed
    game.grid.brightnessPreview_called = false;
    game.grid.was_cleared = false;
    simulateButtonPress(game, ButtonAction::SELECT);

    TEST_ASSERT_EQUAL_STRING("Anim Speed", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_STRING("Normal", game.textDisplay.captured_item.c_str());
    TEST_ASSERT_FALSE(game.grid.brightnessPreview_called);
    TEST_ASSERT_TRUE(game.grid.was_cleared);

    // SELECT without changing skips saveSettings()
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_STRING("Settings", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_INT(SETTINGS_TEST_SAVE_COUNT_ZERO, game.getMemoryCard().mock_saveSettings_call_count);

    // Re-enter and clamp at Slow
    simulateButtonPress(game, ButtonAction::SELECT);
    simulateRotation(game, SETTINGS_TEST_STEPS_EXCEED_MIN);
    TEST_ASSERT_EQUAL_STRING("Slow", game.textDisplay.captured_item.c_str());

    // Clamp at Fast and save
    simulateRotation(game, SETTINGS_TEST_STEPS_EXCEED_MAX);
    TEST_ASSERT_EQUAL_STRING("Fast", game.textDisplay.captured_item.c_str());
    simulateButtonPress(game, ButtonAction::SELECT);

    TEST_ASSERT_EQUAL_STRING("Settings", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AnimationSpeed::FAST), static_cast<int>(game.state.settings.animSpeed));
    TEST_ASSERT_EQUAL_INT(SETTINGS_TEST_SAVE_COUNT_ONE, game.getMemoryCard().mock_saveSettings_call_count);

    // Re-enter, change to Slow, cancel with CLEAR -> remains Fast without saving again
    simulateButtonPress(game, ButtonAction::SELECT);
    simulateRotation(game, SETTINGS_TEST_STEPS_EXCEED_MIN);
    TEST_ASSERT_EQUAL_STRING("Slow", game.textDisplay.captured_item.c_str());
    simulateButtonPress(game, ButtonAction::CLEAR);

    TEST_ASSERT_EQUAL_STRING("Settings", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AnimationSpeed::FAST), static_cast<int>(game.state.settings.animSpeed));
    TEST_ASSERT_EQUAL_INT(SETTINGS_TEST_SAVE_COUNT_ONE, game.getMemoryCard().mock_saveSettings_call_count);
}

// Helper to run BankingPhase for 1 second and assert banked and remaining atRisk scores.
static void assertBankingAfterOneSecond(AnimationSpeed speed, int expectedBanked, int expectedAtRisk) {
    Game game;
    setupGameWithPlayers(game, SETTINGS_TEST_ONE_PLAYER);
    game.state.settings.animSpeed = speed;
    game.state.atRiskScore = SETTINGS_TEST_AT_RISK_SCORE;
    game.currentPhase = game.getPhase<BankingPhase>();
    game.currentPhase->onEnter(game, game.state);
    simulateNoAction(game, SETTINGS_TEST_DT_1000MS);
    TEST_ASSERT_EQUAL_INT(expectedBanked, game.state.players[0].score);
    TEST_ASSERT_EQUAL_INT(expectedAtRisk, game.state.atRiskScore);
}

// Helper to run FarklingPhase for 400ms and assert remaining atRiskScore and unchanged banked score.
static void assertFarklingAfter400Ms(AnimationSpeed speed, int expectedAtRisk) {
    Game game;
    setupGameWithPlayers(game, SETTINGS_TEST_ONE_PLAYER);
    game.state.settings.animSpeed = speed;
    game.state.players[0].score = SETTINGS_TEST_INITIAL_SCORE;
    game.state.atRiskScore = SETTINGS_TEST_AT_RISK_SCORE;
    game.currentPhase = game.getPhase<FarklingPhase>();
    game.currentPhase->onEnter(game, game.state);
    simulateNoAction(game, SETTINGS_TEST_DT_400MS);
    TEST_ASSERT_EQUAL_INT(expectedAtRisk, game.state.atRiskScore);
    TEST_ASSERT_EQUAL_INT(SETTINGS_TEST_INITIAL_SCORE, game.state.players[0].score);
}

// Verifies BankingPhase, FarklingPhase, and PenaltyFarklingPhase Stage 2 drain speeds
// scale by 0.5x / 1.0x / 1.5x while PAIN_DURATION (5s) and EndOfTurnPhase (5s) remain fixed.
void test_Settings_AnimationSpeedMultipliers() {
    // 1. BankingPhase (base 0.5 pts/ms)
    assertBankingAfterOneSecond(AnimationSpeed::SLOW, SETTINGS_TEST_BANKED_SLOW_AFTER_1S, SETTINGS_TEST_BANK_AT_RISK_SLOW_AFTER_1S);
    assertBankingAfterOneSecond(AnimationSpeed::NORMAL, SETTINGS_TEST_BANKED_NORMAL_AFTER_1S, SETTINGS_TEST_BANK_AT_RISK_NORMAL_AFTER_1S);
    assertBankingAfterOneSecond(AnimationSpeed::FAST, SETTINGS_TEST_BANKED_FAST_AFTER_1S, SETTINGS_TEST_BANK_AT_RISK_FAST_AFTER_1S);

    // 2. FarklingPhase (base 1.0 pts/ms)
    assertFarklingAfter400Ms(AnimationSpeed::SLOW, SETTINGS_TEST_FARKLE_AT_RISK_SLOW_AFTER_400MS);
    assertFarklingAfter400Ms(AnimationSpeed::NORMAL, SETTINGS_TEST_FARKLE_AT_RISK_NORMAL_AFTER_400MS);
    assertFarklingAfter400Ms(AnimationSpeed::FAST, SETTINGS_TEST_FARKLE_AT_RISK_FAST_AFTER_400MS);

    // 3. PenaltyFarklingPhase: PAIN_DURATION stays 5000ms, Stage 2 drain scales by multiplier
    const AnimationSpeed speeds[SETTINGS_TEST_SPEED_CASE_COUNT] = {
        AnimationSpeed::SLOW,
        AnimationSpeed::NORMAL,
        AnimationSpeed::FAST
    };
    const int expectedAtRisk[SETTINGS_TEST_SPEED_CASE_COUNT] = {
        SETTINGS_TEST_PENALTY_AT_RISK_SLOW_AFTER_400MS,
        SETTINGS_TEST_PENALTY_AT_RISK_NORMAL_AFTER_400MS,
        SETTINGS_TEST_PENALTY_AT_RISK_FAST_AFTER_400MS
    };
    const int expectedScores[SETTINGS_TEST_SPEED_CASE_COUNT] = {
        SETTINGS_TEST_PENALTY_SCORE_SLOW_AFTER_400MS,
        SETTINGS_TEST_PENALTY_SCORE_NORMAL_AFTER_400MS,
        SETTINGS_TEST_PENALTY_SCORE_FAST_AFTER_400MS
    };

    for (size_t i = 0; i < SETTINGS_TEST_SPEED_CASE_COUNT; ++i) {
        Game game;
        setupGameWithPlayers(game, SETTINGS_TEST_ONE_PLAYER);
        game.state.settings.animSpeed = speeds[i];
        game.state.players[0].score = SETTINGS_TEST_INITIAL_SCORE;
        game.state.players[0].farkle_count = SETTINGS_TEST_TWO_FARKLES;
        game.currentPhase = game.getPhase<PenaltyFarklingPhase>();
        game.currentPhase->onEnter(game, game.state);

        // Full 5s pain stage must not drain regardless of animation speed
        simulateNoAction(game, SETTINGS_TEST_DT_PAIN_5000MS);
        TEST_ASSERT_EQUAL_INT(SETTINGS_TEST_PENALTY_NEGATIVE_AMOUNT, game.state.atRiskScore);
        TEST_ASSERT_EQUAL_INT(SETTINGS_TEST_INITIAL_SCORE, game.state.players[0].score);

        // 400ms into Stage 2 drain scales by multiplier
        simulateNoAction(game, SETTINGS_TEST_DT_400MS);
        TEST_ASSERT_EQUAL_INT(expectedAtRisk[i], game.state.atRiskScore);
        TEST_ASSERT_EQUAL_INT(expectedScores[i], game.state.players[0].score);
    }

    // 4. EndOfTurnPhase timeout remains fixed at 5000ms even at FAST speed
    Game eotGame;
    setupGameWithPlayers(eotGame, SETTINGS_TEST_ONE_PLAYER);
    eotGame.state.settings.animSpeed = AnimationSpeed::FAST;
    eotGame.currentPhase = eotGame.getPhase<EndOfTurnPhase>();
    eotGame.currentPhase->onEnter(eotGame, eotGame.state);

    simulateNoAction(eotGame, SETTINGS_TEST_EOT_WAIT_4990MS);
    TEST_ASSERT_EQUAL_PTR(eotGame.getPhase<EndOfTurnPhase>(), eotGame.currentPhase);
    simulateNoAction(eotGame, SETTINGS_TEST_EOT_WAIT_20MS);
    TEST_ASSERT_EQUAL_PTR(eotGame.getPhase<WaitingPhase>(), eotGame.currentPhase);
}

// Verifies GameState::reset() and Game::setup() preserve loaded global settings,
// push boot brightness scale to all 3 lighting components, and apply boot volume before SFX_STARTUP.
void test_Settings_PreservedAcrossGameReset() {
    Game game;
    Settings custom;
    custom.volume = SETTINGS_TEST_CUSTOM_VOLUME;
    custom.brightness = SETTINGS_TEST_CUSTOM_BRIGHTNESS;
    custom.animSpeed = AnimationSpeed::SLOW;
    game.getMemoryCard().mock_loadSettings_value = custom;

    game.setup();

    TEST_ASSERT_TRUE(game.getMemoryCard().mock_loadSettings_called);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_TEST_DF_VOLUME_CUSTOM, game.soundPlayer.captured_initialVolume);
    TEST_ASSERT_FLOAT_WITHIN(SETTINGS_TEST_FLOAT_TOLERANCE, SETTINGS_TEST_CUSTOM_BRIGHTNESS_SCALE, game.scoreDisplay.captured_brightnessScale);
    TEST_ASSERT_FLOAT_WITHIN(SETTINGS_TEST_FLOAT_TOLERANCE, SETTINGS_TEST_CUSTOM_BRIGHTNESS_SCALE, game.grid.captured_brightnessScale);
    TEST_ASSERT_FLOAT_WITHIN(SETTINGS_TEST_FLOAT_TOLERANCE, SETTINGS_TEST_CUSTOM_BRIGHTNESS_SCALE, game.farkleLights.captured_brightnessScale);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_TEST_CUSTOM_VOLUME, game.state.settings.volume);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_TEST_CUSTOM_BRIGHTNESS, game.state.settings.brightness);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AnimationSpeed::SLOW), static_cast<int>(game.state.settings.animSpeed));

    game.resetGame();

    TEST_ASSERT_EQUAL_UINT8(SETTINGS_TEST_CUSTOM_VOLUME, game.state.settings.volume);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_TEST_CUSTOM_BRIGHTNESS, game.state.settings.brightness);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AnimationSpeed::SLOW), static_cast<int>(game.state.settings.animSpeed));
}

void run_settings_phases_tests() {
    RUN_TEST(test_SettingsMenuPhase_Navigation_AndExit);
    RUN_TEST(test_VolumeSettingsPhase_Clamping_Preview_AndSave);
    RUN_TEST(test_VolumeSettingsPhase_CancelReverts);
    RUN_TEST(test_BrightnessSettingsPhase_Clamping_Preview_AndSave);
    RUN_TEST(test_BrightnessSettingsPhase_CancelReverts);
    RUN_TEST(test_AnimSpeedSettingsPhase_Options_SaveAndCancel);
    RUN_TEST(test_Settings_AnimationSpeedMultipliers);
    RUN_TEST(test_Settings_PreservedAcrossGameReset);
}
