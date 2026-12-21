/**
 * What it is: Holds the real game code to the house rules recorded in `decisions/`.
 *
 * Responsibilities:
 * - Plays the exact cases the owner decided (third farkle below 1,000 points, being passed on the
 *   last turn, a tie after the last round).
 * - Replays every saved case in `decisions/rules/*.cases.json` against the real phases.
 *
 * If one of these fails, either the code is wrong or the decision has changed. Do not edit the
 * saved cases to make it pass: ask the owner.
 */
#include "test_house_rules.h"
#include "Game.h"
#include "../test_utils.h"
#include "phases/WaitingPhase.h"
#include "phases/PenaltyFarklingPhase.h"
#include "phases/EndOfTurnPhase.h"
#include "phases/PostGamePhase_V1.h"
#include <unity.h>
#include <cctype>
#include <fstream>
#include <string>
#include <vector>

// Tests run from src/farkle, so the rules are two folders up.
#define THIRD_FARKLE_CASES "../../decisions/rules/third_farkle.cases.json"
#define LAST_ROUND_CASES "../../decisions/rules/last_round.cases.json"

#define TWO_FARKLES_SO_FAR 2
#define TARGET_SCORE 10000
#define PLAYER_COUNT 3
#define ANA 0
#define BO 1
#define CY 2

// Returns the numbers on one line of a saved-case file, in order; the answer is the last one.
static std::vector<int> numbersIn(const std::string& line) {
    std::vector<int> numbers;
    for (size_t i = 0; i < line.size();) {
        if (isdigit((unsigned char)line[i]) || line[i] == '-') {
            size_t length = 0;
            numbers.push_back(std::stoi(line.substr(i), &length));
            i += length;
        } else {
            ++i;
        }
    }
    return numbers;
}

// Reads a saved-case file (one case to a line). An unreadable file gives no cases, which the callers reject.
static std::vector<std::vector<int>> loadCases(const char* path) {
    std::vector<std::vector<int>> cases;
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        if (line.find("\"given\"") != std::string::npos) cases.push_back(numbersIn(line));
    }
    return cases;
}

// Plays a third farkle in a row for a player on `score` and returns the score they are left with.
static int scoreAfterThirdFarkle(int score) {
    Game game;
    setupGameWithPlayers(game, PLAYER_COUNT);
    game.state.players[ANA].score = score;
    game.state.players[ANA].farkle_count = TWO_FARKLES_SO_FAR;

    simulateButtonPress(game, ButtonAction::FARKLE);
    TEST_ASSERT_EQUAL_PTR(game.getPhase<PenaltyFarklingPhase>(), game.currentPhase);
    while (game.currentPhase != game.getPhase<EndOfTurnPhase>()) simulateNoAction(game);
    return game.state.players[ANA].score;
}

// Ends the last round on `scores`, listed from the player who reached the target first,
// and checks that the game is over with the player at `winner` declared.
static void assertWinnerAfterLastRound(const std::vector<int>& scores, int target, int winner) {
    Game game;
    setupGameWithPlayers(game, (int)scores.size());
    game.setTargetScore(target);
    for (size_t i = 0; i < scores.size(); ++i) game.state.players[i].score = scores[i];
    game.state.finalRoundTriggered = true;
    game.state.currentPlayerIndex = ANA;
    game.currentPhase->onEnter(game, game.state);

    simulateNoAction(game);

    TEST_ASSERT_EQUAL_PTR(game.getPhase<PostGamePhase_V1>(), game.currentPhase);
    simulateNoAction(game); // Let the winner screen draw
    std::string expected = game.state.players[winner].name + " WINS!";
    TEST_ASSERT_EQUAL_STRING(expected.c_str(), game.textDisplay.captured_message.c_str());
}

// Banks one turn of `points` (a multiple of 500) and moves on to the next player.
static void playBankingTurn(Game& game, int points) {
    simulateButtonPress(game, ButtonAction::PLUS_500, points / 500);
    simulateButtonPress(game, ButtonAction::BANK);
    waitForScoreAnimation(game);
    simulateButtonPress(game, ButtonAction::BANK); // Dismiss the end-of-turn screen
}

// Edge case: the player has less than the 1,000 point penalty. Bo's 600 goes to 0, not -400.
// Decision fc5f55ef301b.
void test_HouseRules_ThirdFarkleBelowPenaltyGoesToZero() {
    const int BO_HAS = 600;
    const int BO_IS_LEFT_WITH = 0;
    TEST_ASSERT_EQUAL_INT(BO_IS_LEFT_WITH, scoreAfterThirdFarkle(BO_HAS));
}

// Edge case: one point either side of the 1,000 point penalty, and no score to lose at all.
// Decision fc5f55ef301b.
void test_HouseRules_ThirdFarkleAroundPenalty() {
    const int PENALTY = 1000;
    const int NOTHING = 0;
    const int ONE_POINT = 1;
    TEST_ASSERT_EQUAL_INT(NOTHING, scoreAfterThirdFarkle(NOTHING));
    TEST_ASSERT_EQUAL_INT(NOTHING, scoreAfterThirdFarkle(PENALTY - ONE_POINT));
    TEST_ASSERT_EQUAL_INT(NOTHING, scoreAfterThirdFarkle(PENALTY));
    TEST_ASSERT_EQUAL_INT(ONE_POINT, scoreAfterThirdFarkle(PENALTY + ONE_POINT));
}

// Edge case: every saved case of the third-farkle rule, so the penalty cannot drift.
// Decision fc5f55ef301b.
void test_HouseRules_ThirdFarkleSavedCases() {
    const std::vector<std::vector<int>> cases = loadCases(THIRD_FARKLE_CASES);
    TEST_ASSERT_TRUE_MESSAGE(!cases.empty(), "No saved cases read from " THIRD_FARKLE_CASES);
    for (const std::vector<int>& c : cases) {
        TEST_ASSERT_EQUAL_INT(c.back(), scoreAfterThirdFarkle(c.front()));
    }
}

// Edge case: the first player to reach the target is passed on the last turn. The game is over at
// once; they get no turn to answer. Played through the real buttons. Decision be2851d53574.
void test_HouseRules_PassedOnLastTurnGetsNoReply() {
    const int ANA_REACHES_TARGET = TARGET_SCORE;
    const int BO_FALLS_SHORT = 9000;
    const int CY_PASSES_ANA = 10500;
    Game game;
    setupGameWithPlayers(game, PLAYER_COUNT);
    game.setTargetScore(TARGET_SCORE);

    playBankingTurn(game, ANA_REACHES_TARGET);
    playBankingTurn(game, BO_FALLS_SHORT);
    playBankingTurn(game, CY_PASSES_ANA);
    simulateNoAction(game);

    TEST_ASSERT_EQUAL_INT(ANA, game.state.currentPlayerIndex);
    TEST_ASSERT_EQUAL_PTR(game.getPhase<PostGamePhase_V1>(), game.currentPhase);
    std::string expected = game.state.players[CY].name + " WINS!";
    TEST_ASSERT_EQUAL_STRING(expected.c_str(), game.textDisplay.captured_message.c_str());
}

// Edge case: Ana reaches 10,400 first and Cy ties on the last turn. Ana wins alone.
// Decision 966f67611c6b.
void test_HouseRules_TieGoesToFirstThere() {
    const int TIED_SCORE = 10400;
    const int BO_FALLS_SHORT = 9000;
    assertWinnerAfterLastRound({TIED_SCORE, BO_FALLS_SHORT, TIED_SCORE}, TARGET_SCORE, ANA);
}

// Edge case: every saved case of the last-round rule: ties, late overtakes, one to eight players.
// Decisions be2851d53574 and 966f67611c6b.
void test_HouseRules_LastRoundSavedCases() {
    const std::vector<std::vector<int>> cases = loadCases(LAST_ROUND_CASES);
    TEST_ASSERT_TRUE_MESSAGE(!cases.empty(), "No saved cases read from " LAST_ROUND_CASES);
    for (std::vector<int> c : cases) {
        // A line holds the scores, then the target, then the winner's place.
        int winner = c.back();
        c.pop_back();
        int target = c.back();
        c.pop_back();
        assertWinnerAfterLastRound(c, target, winner);
    }
}

void run_house_rules_tests() {
    RUN_TEST(test_HouseRules_ThirdFarkleBelowPenaltyGoesToZero);
    RUN_TEST(test_HouseRules_ThirdFarkleAroundPenalty);
    RUN_TEST(test_HouseRules_ThirdFarkleSavedCases);
    RUN_TEST(test_HouseRules_PassedOnLastTurnGetsNoReply);
    RUN_TEST(test_HouseRules_TieGoesToFirstThere);
    RUN_TEST(test_HouseRules_LastRoundSavedCases);
}
