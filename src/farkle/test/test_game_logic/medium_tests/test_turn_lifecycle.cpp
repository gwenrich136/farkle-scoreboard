#include "test_turn_lifecycle.h"
#include "Game.h"
#include "../test_utils.h"
#include <unity.h>
#include "Arduino.h"

#define COLOR_FINE_TUNE_SINGLE_STEP 1

/**
 * test_TurnLifecycle_FullSetupAndTurn
 *
 * This test simulates the full user journey from the initial Player Selection Phase
 * to the first turn in WaitingPhase. It verifies:
 * 1. The game starts in selection phase.
 * 2. Navigation through the name pool works.
 * 3. Adding specific players works and assigns them to the roster.
 * 4. The transition to WaitingPhase only happens after players are added.
 * 5. The correct player is active when the game starts.
 */
void test_TurnLifecycle_FullSetupAndTurn() {
    Game game;
    game.setup();
    game.loop();

    // 0. Startup Phase
    TEST_ASSERT_EQUAL_STRING("Farkle!", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_STRING("New Game", game.textDisplay.captured_item.c_str());

    // Transition to Target Score Selection
    simulateButtonPress(game, ButtonAction::SELECT);
    game.loop();

    // 1. Target Score Selection
    TEST_ASSERT_EQUAL_STRING("Target Score", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_STRING("10,000", game.textDisplay.captured_item.c_str());

    // Transition to Color Selection
    simulateButtonPress(game, ButtonAction::SELECT);
    game.loop();

    // 1b. Color Selection (Coarse -> Fine -> Confirm)
    TEST_ASSERT_EQUAL_STRING("Starting Color", game.textDisplay.captured_colorSelectionTitle.c_str());
    simulateButtonPress(game, ButtonAction::SELECT); // Enter Fine Tune
    TEST_ASSERT_EQUAL_STRING("Fine Tune Color", game.textDisplay.captured_colorSelectionTitle.c_str());
    simulateRotation(game, COLOR_FINE_TUNE_SINGLE_STEP); // Fine-tune +1 step
    uint16_t chosenFirstHue = game.textDisplay.captured_colorSelectionHue;
    simulateButtonPress(game, ButtonAction::SELECT); // Confirm -> Player Selection
    game.loop();

    // 2. Initial selection state (Geewee selected)
    TEST_ASSERT_EQUAL_STRING("Add Player", game.textDisplay.captured_title.c_str());
    TEST_ASSERT_EQUAL_STRING("Geewee", game.textDisplay.captured_item.c_str());

    // 3. Navigate to "Coach"
    simulateRotation(game, 1); // Sammy
    simulateRotation(game, 1); // Coach

    // 4. Add Coach
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_INT(1, game.state.players.size());
    TEST_ASSERT_EQUAL_STRING("Coach", game.state.players[0].name.c_str());
    TEST_ASSERT_EQUAL_UINT16(chosenFirstHue, game.state.players[0].hue);

    // 5. Add "Alex"
    // After adding Coach (index 2), Sheshe is now at index 2.
    // Alex is at index 3. So one Rotation is needed.
    simulateRotation(game, 1); // Alex
    simulateButtonPress(game, ButtonAction::SELECT);
    TEST_ASSERT_EQUAL_INT(2, game.state.players.size());
    TEST_ASSERT_EQUAL_STRING("Alex", game.state.players[1].name.c_str());
    uint16_t expectedSecondHue = static_cast<uint16_t>((static_cast<uint32_t>(chosenFirstHue) + IRRATIONAL_RATIO_JUMP) % HUE_MAX_16BIT);
    TEST_ASSERT_EQUAL_UINT16(expectedSecondHue, game.state.players[1].hue);

    // 6. Start Game
    simulateButtonPress(game, ButtonAction::FARKLE);

    // Should be in WaitingPhase, showing first player (Coach)
    TEST_ASSERT_EQUAL_STRING("Coach", game.textDisplay.captured_p1Name.c_str());
    TEST_ASSERT_EQUAL_STRING("1st", game.textDisplay.captured_p1Place.c_str());
    TEST_ASSERT_EQUAL_INT(0, game.state.currentPlayerIndex);
}

#define LIFECYCLE_PLAYER_COUNT 4
#define PLAYER_ZERO_INDEX 0
#define PLAYER_ONE_INDEX 1
#define ZERO_POINTS 0
#define ZERO_FARKLES 0
#define SINGLE_FARKLE 1
#define PENALTY_TRIGGER_FARKLE_COUNT 2
#define EXPECTED_ONE_RECORD 1
#define EXPECTED_TWO_RECORDS 2

#define STANDARD_TURN_PLUS_500_PRESSES 3
#define STANDARD_TURN_EXPECTED_SCORE 1500

#define FARKLE_INITIAL_SCORE 2000
#define FARKLE_AT_RISK_500_PRESSES 1
#define FARKLE_AT_RISK_100_PRESSES 2
#define FARKLE_AT_RISK_50_PRESSES 1
#define FARKLE_EXPECTED_LOST_AT_RISK 750

#define ZERO_RISK_INITIAL_SCORE 1000

#define PENALTY_INITIAL_SCORE 2500
#define PENALTY_AT_RISK_500_PRESSES 1
#define PENALTY_AT_RISK_100_PRESSES 1
#define PENALTY_AT_RISK_50_PRESSES 1
#define PENALTY_EXPECTED_LOST_AT_RISK 650
#define PENALTY_AMOUNT 1000
#define PENALTY_EXPECTED_FINAL_SCORE (PENALTY_INITIAL_SCORE - PENALTY_AMOUNT)
#define PENALTY_PAIN_ADVANCE_MS 5000

#define POST_FARKLE_BANK_500_PRESSES 1
#define POST_FARKLE_BANK_EXPECTED_SCORE 500

// Verifies that a standard turn correctly banks the score, logs a 64-bit record with lostAtRisk == 0, and advances to the next player.
void test_TurnLifecycle_StandardTurn() {
    Game game;
    setupGameWithPlayers(game, LIFECYCLE_PLAYER_COUNT);

    // Simulate scoring 1500 (3 x 500)
    simulateButtonPress(game, ButtonAction::PLUS_500, STANDARD_TURN_PLUS_500_PRESSES);
    
    // Start banking
    simulateButtonPress(game, ButtonAction::BANK);

    while(game.state.atRiskScore > ZERO_POINTS) {
        simulateNoAction(game);
    }

    simulateButtonPress(game, ButtonAction::BANK);

    TEST_ASSERT_EQUAL_INT(PLAYER_ONE_INDEX, game.state.currentPlayerIndex);
    TEST_ASSERT_EQUAL_INT(STANDARD_TURN_EXPECTED_SCORE, game.state.players[PLAYER_ZERO_INDEX].score);
    TEST_ASSERT_EQUAL_INT(ZERO_POINTS, game.state.atRiskScore);
    TEST_ASSERT_EQUAL_INT(ZERO_POINTS, game.state.lostAtRiskThisTurn);

    // Verify 64-bit journal append
    TEST_ASSERT_TRUE(game.getMemoryCard().mock_appendTurnRecord_called);
    TEST_ASSERT_EQUAL_INT(EXPECTED_ONE_RECORD, game.getMemoryCard().mock_appendTurnRecord_args.size());
    uint64_t record = game.getMemoryCard().mock_appendTurnRecord_args[0];
    TEST_ASSERT_EQUAL_INT(STANDARD_TURN_EXPECTED_SCORE, TurnRecord::unpackScore(record));
    TEST_ASSERT_TRUE(PLAYER_ZERO_INDEX == TurnRecord::unpackPlayerIndex(record));
    TEST_ASSERT_TRUE(ZERO_FARKLES == TurnRecord::unpackFarkleCount(record));
    TEST_ASSERT_FALSE(TurnRecord::unpackFinalRound(record));
    TEST_ASSERT_FALSE(TurnRecord::unpackPenalty(record));
    TEST_ASSERT_TRUE(ZERO_POINTS == TurnRecord::unpackLostAtRisk(record));
}

// Verifies a standard Farkle with unbanked points captures lostAtRisk before draining and resets lostAtRiskThisTurn after logging.
void test_TurnLifecycle_StandardFarkle_CapturesLostAtRisk() {
    Game game;
    setupGameWithPlayers(game, LIFECYCLE_PLAYER_COUNT);
    game.state.players[PLAYER_ZERO_INDEX].score = FARKLE_INITIAL_SCORE;

    simulateButtonPress(game, ButtonAction::PLUS_500, FARKLE_AT_RISK_500_PRESSES);
    simulateButtonPress(game, ButtonAction::PLUS_100, FARKLE_AT_RISK_100_PRESSES);
    simulateButtonPress(game, ButtonAction::PLUS_50, FARKLE_AT_RISK_50_PRESSES);
    simulateButtonPress(game, ButtonAction::FARKLE);

    TEST_ASSERT_EQUAL_INT(FARKLE_EXPECTED_LOST_AT_RISK, game.state.lostAtRiskThisTurn);

    while (game.state.atRiskScore > ZERO_POINTS) {
        simulateNoAction(game);
    }

    simulateButtonPress(game, ButtonAction::BANK);

    TEST_ASSERT_EQUAL_INT(PLAYER_ONE_INDEX, game.state.currentPlayerIndex);
    TEST_ASSERT_EQUAL_INT(FARKLE_INITIAL_SCORE, game.state.players[PLAYER_ZERO_INDEX].score);
    TEST_ASSERT_EQUAL_INT(SINGLE_FARKLE, game.state.players[PLAYER_ZERO_INDEX].farkle_count);
    TEST_ASSERT_EQUAL_INT(ZERO_POINTS, game.state.lostAtRiskThisTurn);
    TEST_ASSERT_EQUAL_INT(EXPECTED_ONE_RECORD, game.getMemoryCard().mock_appendTurnRecord_args.size());

    uint64_t record = game.getMemoryCard().mock_appendTurnRecord_args[0];
    TEST_ASSERT_EQUAL_INT(FARKLE_INITIAL_SCORE, TurnRecord::unpackScore(record));
    TEST_ASSERT_TRUE(PLAYER_ZERO_INDEX == TurnRecord::unpackPlayerIndex(record));
    TEST_ASSERT_TRUE(SINGLE_FARKLE == TurnRecord::unpackFarkleCount(record));
    TEST_ASSERT_FALSE(TurnRecord::unpackFinalRound(record));
    TEST_ASSERT_FALSE(TurnRecord::unpackPenalty(record));
    TEST_ASSERT_TRUE(FARKLE_EXPECTED_LOST_AT_RISK == TurnRecord::unpackLostAtRisk(record));
}

// Verifies a standard Farkle with 0 unbanked points logs lostAtRisk == 0.
void test_TurnLifecycle_StandardFarkle_ZeroAtRisk() {
    Game game;
    setupGameWithPlayers(game, LIFECYCLE_PLAYER_COUNT);
    game.state.players[PLAYER_ZERO_INDEX].score = ZERO_RISK_INITIAL_SCORE;

    simulateButtonPress(game, ButtonAction::FARKLE);
    // Advance once so FarklingPhase::onUpdate sees atRiskScore == 0 and transitions to EndOfTurnPhase.
    simulateNoAction(game);
    simulateButtonPress(game, ButtonAction::BANK);

    TEST_ASSERT_EQUAL_INT(PLAYER_ONE_INDEX, game.state.currentPlayerIndex);
    TEST_ASSERT_EQUAL_INT(ZERO_POINTS, game.state.lostAtRiskThisTurn);
    TEST_ASSERT_EQUAL_INT(EXPECTED_ONE_RECORD, game.getMemoryCard().mock_appendTurnRecord_args.size());

    uint64_t record = game.getMemoryCard().mock_appendTurnRecord_args[0];
    TEST_ASSERT_EQUAL_INT(ZERO_RISK_INITIAL_SCORE, TurnRecord::unpackScore(record));
    TEST_ASSERT_TRUE(PLAYER_ZERO_INDEX == TurnRecord::unpackPlayerIndex(record));
    TEST_ASSERT_TRUE(SINGLE_FARKLE == TurnRecord::unpackFarkleCount(record));
    TEST_ASSERT_FALSE(TurnRecord::unpackFinalRound(record));
    TEST_ASSERT_FALSE(TurnRecord::unpackPenalty(record));
    TEST_ASSERT_TRUE(ZERO_POINTS == TurnRecord::unpackLostAtRisk(record));
}

// Verifies a 3rd consecutive penalty Farkle captures lostAtRisk before overwriting atRiskScore with the negative penalty.
void test_TurnLifecycle_PenaltyFarkle_CapturesLostAtRiskBeforeOverwrite() {
    Game game;
    setupGameWithPlayers(game, LIFECYCLE_PLAYER_COUNT);
    game.state.players[PLAYER_ZERO_INDEX].score = PENALTY_INITIAL_SCORE;
    game.state.players[PLAYER_ZERO_INDEX].farkle_count = PENALTY_TRIGGER_FARKLE_COUNT;

    simulateButtonPress(game, ButtonAction::PLUS_500, PENALTY_AT_RISK_500_PRESSES);
    simulateButtonPress(game, ButtonAction::PLUS_100, PENALTY_AT_RISK_100_PRESSES);
    simulateButtonPress(game, ButtonAction::PLUS_50, PENALTY_AT_RISK_50_PRESSES);
    simulateButtonPress(game, ButtonAction::FARKLE);

    TEST_ASSERT_EQUAL_INT(PENALTY_EXPECTED_LOST_AT_RISK, game.state.lostAtRiskThisTurn);
    TEST_ASSERT_EQUAL_INT(-PENALTY_AMOUNT, game.state.atRiskScore);

    // Advance past THE_PAIN, drain THE_DRAIN to 0, then step out of THE_AFTERMATH into EndOfTurnPhase.
    simulateNoAction(game, PENALTY_PAIN_ADVANCE_MS);
    while (game.state.atRiskScore != ZERO_POINTS) {
        simulateNoAction(game);
    }
    simulateNoAction(game);
    simulateButtonPress(game, ButtonAction::BANK);

    TEST_ASSERT_EQUAL_INT(PLAYER_ONE_INDEX, game.state.currentPlayerIndex);
    TEST_ASSERT_EQUAL_INT(PENALTY_EXPECTED_FINAL_SCORE, game.state.players[PLAYER_ZERO_INDEX].score);
    TEST_ASSERT_EQUAL_INT(ZERO_FARKLES, game.state.players[PLAYER_ZERO_INDEX].farkle_count);
    TEST_ASSERT_FALSE(game.state.penaltyAppliedThisTurn);
    TEST_ASSERT_EQUAL_INT(ZERO_POINTS, game.state.lostAtRiskThisTurn);
    TEST_ASSERT_EQUAL_INT(EXPECTED_ONE_RECORD, game.getMemoryCard().mock_appendTurnRecord_args.size());

    uint64_t record = game.getMemoryCard().mock_appendTurnRecord_args[0];
    TEST_ASSERT_EQUAL_INT(PENALTY_EXPECTED_FINAL_SCORE, TurnRecord::unpackScore(record));
    TEST_ASSERT_TRUE(PLAYER_ZERO_INDEX == TurnRecord::unpackPlayerIndex(record));
    TEST_ASSERT_TRUE(ZERO_FARKLES == TurnRecord::unpackFarkleCount(record));
    TEST_ASSERT_FALSE(TurnRecord::unpackFinalRound(record));
    TEST_ASSERT_TRUE(TurnRecord::unpackPenalty(record));
    TEST_ASSERT_TRUE(PENALTY_EXPECTED_LOST_AT_RISK == TurnRecord::unpackLostAtRisk(record));
}

// Verifies a banked turn following a Farkle logs lostAtRisk == 0 without leaking the previous turn's value.
void test_TurnLifecycle_BankAfterFarkle_LogsZeroLostAtRisk() {
    Game game;
    setupGameWithPlayers(game, LIFECYCLE_PLAYER_COUNT);
    game.state.players[PLAYER_ZERO_INDEX].score = FARKLE_INITIAL_SCORE;

    // Turn 1: Player 0 Farkles with unbanked points.
    simulateButtonPress(game, ButtonAction::PLUS_500, FARKLE_AT_RISK_500_PRESSES);
    simulateButtonPress(game, ButtonAction::PLUS_100, FARKLE_AT_RISK_100_PRESSES);
    simulateButtonPress(game, ButtonAction::PLUS_50, FARKLE_AT_RISK_50_PRESSES);
    simulateButtonPress(game, ButtonAction::FARKLE);
    while (game.state.atRiskScore > ZERO_POINTS) {
        simulateNoAction(game);
    }
    simulateButtonPress(game, ButtonAction::BANK);

    TEST_ASSERT_EQUAL_INT(ZERO_POINTS, game.state.lostAtRiskThisTurn);

    // Turn 2: Player 1 banks points normally.
    simulateButtonPress(game, ButtonAction::PLUS_500, POST_FARKLE_BANK_500_PRESSES);
    simulateButtonPress(game, ButtonAction::BANK);
    while (game.state.atRiskScore > ZERO_POINTS) {
        simulateNoAction(game);
    }
    simulateButtonPress(game, ButtonAction::BANK);

    TEST_ASSERT_EQUAL_INT(EXPECTED_TWO_RECORDS, game.getMemoryCard().mock_appendTurnRecord_args.size());
    TEST_ASSERT_TRUE(FARKLE_EXPECTED_LOST_AT_RISK == TurnRecord::unpackLostAtRisk(game.getMemoryCard().mock_appendTurnRecord_args[0]));

    uint64_t bankedRecord = game.getMemoryCard().mock_appendTurnRecord_args[1];
    TEST_ASSERT_EQUAL_INT(POST_FARKLE_BANK_EXPECTED_SCORE, TurnRecord::unpackScore(bankedRecord));
    TEST_ASSERT_TRUE(PLAYER_ONE_INDEX == TurnRecord::unpackPlayerIndex(bankedRecord));
    TEST_ASSERT_TRUE(ZERO_FARKLES == TurnRecord::unpackFarkleCount(bankedRecord));
    TEST_ASSERT_FALSE(TurnRecord::unpackFinalRound(bankedRecord));
    TEST_ASSERT_FALSE(TurnRecord::unpackPenalty(bankedRecord));
    TEST_ASSERT_TRUE(ZERO_POINTS == TurnRecord::unpackLostAtRisk(bankedRecord));
}

// Verifies that the game correctly cycles through all players.
void test_TurnLifecycle_RoundRobin() {
    Game game;
    setupGameWithPlayers(game, 4);

    for (int i = 0; i < 4; i++) {
        simulateButtonPress(game, ButtonAction::PLUS_500, 2);
        
        // Start banking
        simulateButtonPress(game, ButtonAction::BANK);

        while(game.state.atRiskScore > 0) {
            simulateNoAction(game);
        }

        simulateButtonPress(game, ButtonAction::BANK);
    }

    TEST_ASSERT_EQUAL_INT(0, game.state.currentPlayerIndex);
}

// Verifies that the clear button resets the atRiskScore to 0.
void test_TurnLifecycle_ClearButton() {
    Game game;
    setupGameWithPlayers(game, 4);
    simulateButtonPress(game, ButtonAction::PLUS_500, 2);
    simulateButtonPress(game, ButtonAction::CLEAR);

    TEST_ASSERT_EQUAL_INT(0, game.state.atRiskScore);
}

void run_turn_lifecycle_tests() {
    RUN_TEST(test_TurnLifecycle_FullSetupAndTurn);
    RUN_TEST(test_TurnLifecycle_StandardTurn);
    RUN_TEST(test_TurnLifecycle_StandardFarkle_CapturesLostAtRisk);
    RUN_TEST(test_TurnLifecycle_StandardFarkle_ZeroAtRisk);
    RUN_TEST(test_TurnLifecycle_PenaltyFarkle_CapturesLostAtRiskBeforeOverwrite);
    RUN_TEST(test_TurnLifecycle_BankAfterFarkle_LogsZeroLostAtRisk);
    RUN_TEST(test_TurnLifecycle_RoundRobin);
    RUN_TEST(test_TurnLifecycle_ClearButton);
}
