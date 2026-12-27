#include "test_main_menu_navigation.h"
#include "Game.h"
#include "../test_utils.h"
#include <unity.h>

#define MM_TWO_PLAYERS 2
#define MM_MODIFIED_TARGET_SCORE 6000
#define MM_SAVED_VOLUME 7
#define MM_SAVED_BRIGHTNESS 11
#define MM_VOLUME_STEP_DOWN -1
#define MM_BRIGHTNESS_STEP_DOWN -2
#define MM_AT_RISK_SCORE 500
#define MM_INITIAL_BANKED_SCORE 2000
#define MM_PENALTY_TRIGGER_FARKLES 2
#define MM_DELTA_STEP_MS 100
#define MM_ZERO_PLAYERS 0
#define MM_ONE_PLAYER 1

// Verifies that MAIN_MENU from pre-game and settings sub-editor phases returns cleanly to
// StartupPhase, stops active SFX, reverts unsaved volume/brightness previews, resets the
// SettingsMenuPhase cursor, and resets volatile GameState (including targetScore) while
// preserving saved settings.
void test_MainMenu_FromPreGameResetsStateAndSettingsPreview() {
    Game game;
    game.setup();
    game.state.settings.volume = MM_SAVED_VOLUME;
    game.state.settings.brightness = MM_SAVED_BRIGHTNESS;

    // Modify target score, enter ColorSelection, then escape via MAIN_MENU
    simulateButtonPress(game, ButtonAction::SELECT); // Startup -> TargetScore
    game.state.targetScore = MM_MODIFIED_TARGET_SCORE;
    simulateButtonPress(game, ButtonAction::SELECT); // TargetScore -> ColorSelection
    simulateButtonPress(game, ButtonAction::MAIN_MENU);

    TEST_ASSERT_EQUAL_PTR(game.getPhase<StartupPhase>(), game.currentPhase);
    TEST_ASSERT_EQUAL_INT(DEFAULT_TARGET_SCORE, game.state.targetScore);
    TEST_ASSERT_EQUAL_INT(MM_ZERO_PLAYERS, game.state.players.size());

    // Add a player in PlayerSelection, then escape via MAIN_MENU
    simulateButtonPress(game, ButtonAction::SELECT); // Startup -> TargetScore
    simulateButtonPress(game, ButtonAction::SELECT); // TargetScore -> ColorSelection
    simulateButtonPress(game, ButtonAction::FARKLE); // ColorSelection -> PlayerSelection
    game.loop();
    simulateButtonPress(game, ButtonAction::SELECT); // Add first player
    TEST_ASSERT_EQUAL_INT(MM_ONE_PLAYER, game.state.players.size());
    simulateButtonPress(game, ButtonAction::MAIN_MENU);

    TEST_ASSERT_EQUAL_PTR(game.getPhase<StartupPhase>(), game.currentPhase);
    TEST_ASSERT_EQUAL_INT(MM_ZERO_PLAYERS, game.state.players.size());

    // Enter BrightnessSettingsPhase, preview lower brightness, then escape via MAIN_MENU
    simulateRotation(game, 1); // New Game -> Settings
    simulateButtonPress(game, ButtonAction::SELECT); // Startup -> SettingsMenu
    simulateRotation(game, 1); // Volume -> Brightness
    simulateButtonPress(game, ButtonAction::SELECT); // SettingsMenu -> BrightnessSettings
    simulateRotation(game, MM_BRIGHTNESS_STEP_DOWN);
    simulateButtonPress(game, ButtonAction::MAIN_MENU);

    TEST_ASSERT_EQUAL_PTR(game.getPhase<StartupPhase>(), game.currentPhase);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, Settings::brightnessScaleFor(MM_SAVED_BRIGHTNESS),
                             game.grid.captured_brightnessScale);
    TEST_ASSERT_EQUAL_UINT8(MM_SAVED_BRIGHTNESS, game.state.settings.brightness);

    // Re-entering SettingsMenu confirms cursor was reset to "Volume" (index 0)
    simulateRotation(game, 1); // New Game -> Settings
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_STRING("Volume", game.textDisplay.captured_item.c_str());

    // Enter VolumeSettingsPhase, preview lower volume (plays SFX_BANKING), then escape via MAIN_MENU
    simulateButtonPress(game, ButtonAction::SELECT);
    simulateRotation(game, MM_VOLUME_STEP_DOWN);
    TEST_ASSERT_FALSE(game.soundPlayer.stop_called);
    simulateButtonPress(game, ButtonAction::MAIN_MENU);

    TEST_ASSERT_EQUAL_PTR(game.getPhase<StartupPhase>(), game.currentPhase);
    TEST_ASSERT_TRUE(game.soundPlayer.stop_called);
    TEST_ASSERT_EQUAL_UINT8(Settings::dfPlayerVolumeFor(MM_SAVED_VOLUME),
                            game.soundPlayer.captured_volume);
    TEST_ASSERT_EQUAL_UINT8(MM_SAVED_VOLUME, game.state.settings.volume);
}

// Verifies that MAIN_MENU while already on StartupPhase is a no-op.
void test_MainMenu_FromStartupIsNoOp() {
    Game game;
    game.setup();
    game.loop();
    game.grid.was_reset = false;
    game.soundPlayer.stop_called = false;

    simulateButtonPress(game, ButtonAction::MAIN_MENU);

    TEST_ASSERT_EQUAL_PTR(game.getPhase<StartupPhase>(), game.currentPhase);
    TEST_ASSERT_FALSE(game.grid.was_reset);
    TEST_ASSERT_FALSE(game.soundPlayer.stop_called);
}

// Verifies that MAIN_MENU during WaitingPhase clears volatile state and returns to
// StartupPhase without deleting the active partial game on MemoryCard.
void test_MainMenu_FromWaitingPhasePreservesActiveGame() {
    Game game;
    setupGameWithPlayers(game, MM_TWO_PLAYERS);
    game.state.atRiskScore = MM_AT_RISK_SCORE;
    game.getMemoryCard().mock_hasActiveGame_result = true;

    simulateButtonPress(game, ButtonAction::MAIN_MENU);

    TEST_ASSERT_EQUAL_PTR(game.getPhase<StartupPhase>(), game.currentPhase);
    TEST_ASSERT_FALSE(game.getMemoryCard().mock_clearActiveGame_called);
    TEST_ASSERT_EQUAL_INT(MM_ZERO_PLAYERS, game.state.players.size());
    TEST_ASSERT_EQUAL_INT(0, game.state.atRiskScore);
    TEST_ASSERT_EQUAL_STRING("Resume Game", game.textDisplay.captured_item.c_str());
}

// Verifies that MAIN_MENU is blocked during BankingPhase, FarklingPhase,
// PenaltyFarklingPhase, and EndOfTurnPhase.
void test_MainMenu_BlockedDuringAnimationsAndEndOfTurn() {
    // BankingPhase
    {
        Game game;
        setupGameWithPlayers(game, MM_TWO_PLAYERS);
        game.state.atRiskScore = MM_AT_RISK_SCORE;
        simulateButtonPress(game, ButtonAction::BANK);
        TEST_ASSERT_EQUAL_PTR(game.getPhase<BankingPhase>(), game.currentPhase);

        simulateButtonPress(game, ButtonAction::MAIN_MENU, 1, MM_DELTA_STEP_MS);
        TEST_ASSERT_EQUAL_PTR(game.getPhase<BankingPhase>(), game.currentPhase);
    }

    // FarklingPhase
    {
        Game game;
        setupGameWithPlayers(game, MM_TWO_PLAYERS);
        game.state.atRiskScore = MM_AT_RISK_SCORE;
        simulateButtonPress(game, ButtonAction::FARKLE);
        TEST_ASSERT_EQUAL_PTR(game.getPhase<FarklingPhase>(), game.currentPhase);

        simulateButtonPress(game, ButtonAction::MAIN_MENU, 1, MM_DELTA_STEP_MS);
        TEST_ASSERT_EQUAL_PTR(game.getPhase<FarklingPhase>(), game.currentPhase);
    }

    // PenaltyFarklingPhase
    {
        Game game;
        setupGameWithPlayers(game, MM_TWO_PLAYERS);
        game.state.players[0].score = MM_INITIAL_BANKED_SCORE;
        game.state.players[0].farkle_count = MM_PENALTY_TRIGGER_FARKLES;
        simulateButtonPress(game, ButtonAction::FARKLE);
        TEST_ASSERT_EQUAL_PTR(game.getPhase<PenaltyFarklingPhase>(), game.currentPhase);

        simulateButtonPress(game, ButtonAction::MAIN_MENU, 1, MM_DELTA_STEP_MS);
        TEST_ASSERT_EQUAL_PTR(game.getPhase<PenaltyFarklingPhase>(), game.currentPhase);
    }

    // EndOfTurnPhase
    {
        Game game;
        setupGameWithPlayers(game, MM_TWO_PLAYERS);
        game.currentPhase = game.getPhase<EndOfTurnPhase>();
        game.currentPhase->onEnter(game, game.state);

        simulateButtonPress(game, ButtonAction::MAIN_MENU, 1, MM_DELTA_STEP_MS);
        TEST_ASSERT_EQUAL_PTR(game.getPhase<EndOfTurnPhase>(), game.currentPhase);
        TEST_ASSERT_FALSE(game.getMemoryCard().mock_appendTurnRecord_called);
    }
}

// Verifies that PostGamePhase_V1 blocks MAIN_MENU until archival runs on its first update(),
// after which MAIN_MENU returns cleanly to StartupPhase.
void test_MainMenu_FromPostGameExitsAfterFinalization() {
    Game game;
    setupGameWithPlayers(game, MM_TWO_PLAYERS);
    game.currentPhase = game.getPhase<PostGamePhase_V1>();
    game.currentPhase->onEnter(game, game.state);

    // Before first update(): m_finalized is false, so MAIN_MENU is blocked
    TEST_ASSERT_FALSE(game.currentPhase->canReturnToMainMenu());
    simulateButtonPress(game, ButtonAction::MAIN_MENU);
    TEST_ASSERT_EQUAL_PTR(game.getPhase<PostGamePhase_V1>(), game.currentPhase);
    TEST_ASSERT_TRUE(game.getMemoryCard().mock_finalizeGame_called);
    TEST_ASSERT_TRUE(game.currentPhase->canReturnToMainMenu());

    // After finalization: MAIN_MENU exits to StartupPhase
    simulateButtonPress(game, ButtonAction::MAIN_MENU);
    TEST_ASSERT_EQUAL_PTR(game.getPhase<StartupPhase>(), game.currentPhase);
}

void run_main_menu_navigation_tests() {
    RUN_TEST(test_MainMenu_FromPreGameResetsStateAndSettingsPreview);
    RUN_TEST(test_MainMenu_FromStartupIsNoOp);
    RUN_TEST(test_MainMenu_FromWaitingPhasePreservesActiveGame);
    RUN_TEST(test_MainMenu_BlockedDuringAnimationsAndEndOfTurn);
    RUN_TEST(test_MainMenu_FromPostGameExitsAfterFinalization);
}
