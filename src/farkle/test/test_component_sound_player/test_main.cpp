#include <unity.h>
#include "SoundPlayer.h"
#include "Arduino.h"
#include "DFRobotDFPlayerMini.h"

SoundPlayer player;
extern MockSerial Serial1;

void setUp(void) {
    player = SoundPlayer(); // Reset
    player._dfPlayer.begin_called = false;
    player._dfPlayer.ack_enabled = true;
    player._dfPlayer.reset_enabled = true;
    player._dfPlayer.current_volume = 0;
    player._dfPlayer.last_played_file = 0;
    player._dfPlayer.stop_called = false;
    player._dfPlayer.call_order.clear();
}

void tearDown(void) {}

#define SOUND_TEST_CUSTOM_BOOT_VOLUME 12
#define SOUND_TEST_MID_VOLUME 24
#define SOUND_TEST_OVER_MAX_VOLUME 45
#define SOUND_TEST_ZERO_VOLUME 0
#define SOUND_TEST_MIN_BOOT_CALLS 3

// Verifies begin() configures UART, applies DEFAULT_SOUND_VOLUME (19), and triggers SFX_STARTUP.
void test_begin_initializes_serial_and_volume() {
    player.begin();
    TEST_ASSERT_TRUE(player._dfPlayer.begin_called);
    TEST_ASSERT_EQUAL_UINT8(DEFAULT_SOUND_VOLUME, player._dfPlayer.current_volume);
    TEST_ASSERT_EQUAL_INT(SFX_STARTUP, player._dfPlayer.last_played_file);
}

// Verifies setVolume() clamps values to 0-30 and forwards them to DFPlayer,
// and begin(initialVolume) applies a custom boot volume strictly before SFX_STARTUP plays.
void test_setVolume_clamps_and_updates_dfplayer() {
    player.begin(SOUND_TEST_CUSTOM_BOOT_VOLUME);
    TEST_ASSERT_EQUAL_UINT8(SOUND_TEST_CUSTOM_BOOT_VOLUME, player._dfPlayer.current_volume);
    TEST_ASSERT_EQUAL_INT(SFX_STARTUP, player._dfPlayer.last_played_file);
    TEST_ASSERT_EQUAL_INT(SOUND_TEST_MIN_BOOT_CALLS, static_cast<int>(player._dfPlayer.call_order.size()));
    TEST_ASSERT_EQUAL_STRING("begin", player._dfPlayer.call_order[0].c_str());
    TEST_ASSERT_EQUAL_STRING("volume", player._dfPlayer.call_order[1].c_str());
    TEST_ASSERT_EQUAL_STRING("playMp3Folder", player._dfPlayer.call_order[2].c_str());

    player.setVolume(SOUND_TEST_MID_VOLUME);
    TEST_ASSERT_EQUAL_UINT8(SOUND_TEST_MID_VOLUME, player._dfPlayer.current_volume);

    player.setVolume(SOUND_TEST_OVER_MAX_VOLUME);
    TEST_ASSERT_EQUAL_UINT8(SOUND_VOLUME_MAX, player._dfPlayer.current_volume);

    player.setVolume(SOUND_TEST_ZERO_VOLUME);
    TEST_ASSERT_EQUAL_UINT8(SOUND_VOLUME_MIN, player._dfPlayer.current_volume);
}

// Edge case (Issue #179): DFRobotDFPlayerMini deadlocks in sendStack() when ACK mode is enabled
// and any ACK is missed while _isAvailable is latched true (by 0x3D PlayFinished or a prior TimeOut).
// SoundPlayer must initialize DFPlayer with isACK=false for non-blocking fire-and-forget UART writes.
void test_begin_disables_ack_to_prevent_deadlock() {
    player.begin();
    TEST_ASSERT_TRUE(player._dfPlayer.begin_called);
    TEST_ASSERT_FALSE(player._dfPlayer.ack_enabled);
    TEST_ASSERT_TRUE(player._dfPlayer.reset_enabled);
}

void test_play_maps_enum_directly_to_file() {
    player.play(SFX_BANKING); // SFX_BANKING = 4
    TEST_ASSERT_EQUAL_INT(4, player._dfPlayer.last_played_file);
    TEST_ASSERT_FALSE(player._dfPlayer.stop_called);
}

void test_play_system_sound_maps_directly() {
    player.play(SFX_STARTUP); // SFX_STARTUP = 100
    TEST_ASSERT_EQUAL_INT(100, player._dfPlayer.last_played_file);
}

void test_stop_stops_active_sustaining_effect() {
    player.play(SFX_BANKING);
    TEST_ASSERT_FALSE(player._dfPlayer.stop_called);

    player.stop();
    TEST_ASSERT_TRUE(player._dfPlayer.stop_called);
}

void test_stop_ignores_one_shots() {
    player.play(SFX_SCORE_LOW);
    TEST_ASSERT_FALSE(player._dfPlayer.stop_called);

    player.stop(); // Should do nothing for one-shots
    TEST_ASSERT_FALSE(player._dfPlayer.stop_called);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_begin_initializes_serial_and_volume);
    RUN_TEST(test_begin_disables_ack_to_prevent_deadlock);
    RUN_TEST(test_setVolume_clamps_and_updates_dfplayer);
    RUN_TEST(test_play_maps_enum_directly_to_file);
    RUN_TEST(test_play_system_sound_maps_directly);
    RUN_TEST(test_stop_stops_active_sustaining_effect);
    RUN_TEST(test_stop_ignores_one_shots);
    return UNITY_END();
}
