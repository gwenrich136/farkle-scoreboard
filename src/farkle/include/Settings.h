#ifndef SETTINGS_H
#define SETTINGS_H

/**
 * Settings
 *
 * Defines persistent global device preferences stored in /sys/settings.jsn
 * separately from per-game match state.
 *
 * Responsibilities:
 * - Store user-configurable volume (1-11), brightness (1-11), and animation speed.
 * - Clamp raw integer values into safe, valid ranges.
 * - Convert setting levels into DFPlayer volume (0-30), brightness scale ((0.0, 1.0]),
 *   and animation drain-speed multipliers (0.5x / 1.0x / 1.5x).
 */

#include <cstdint>

#define SETTINGS_VOLUME_MIN 1
#define SETTINGS_VOLUME_MAX 11
#define SETTINGS_VOLUME_DEFAULT 7

#define SETTINGS_BRIGHTNESS_MIN 1
#define SETTINGS_BRIGHTNESS_MAX 11
#define SETTINGS_BRIGHTNESS_DEFAULT 11

#define SETTINGS_ANIM_SPEED_MIN 0
#define SETTINGS_ANIM_SPEED_MAX 2

#define SETTINGS_DFPLAYER_VOLUME_MIN 0
#define SETTINGS_DFPLAYER_VOLUME_MAX 30
#define SETTINGS_DFPLAYER_ROUNDING_OFFSET 5

#define SETTINGS_BRIGHTNESS_SCALE_MAX 1.0f

#define SETTINGS_ANIM_SPEED_MULTIPLIER_SLOW 0.5f
#define SETTINGS_ANIM_SPEED_MULTIPLIER_NORMAL 1.0f
#define SETTINGS_ANIM_SPEED_MULTIPLIER_FAST 1.5f

enum class AnimationSpeed : uint8_t {
    SLOW = 0,
    NORMAL = 1,
    FAST = 2
};

struct Settings {
    uint8_t volume;
    uint8_t brightness;
    AnimationSpeed animSpeed;

    Settings()
        : volume(SETTINGS_VOLUME_DEFAULT),
          brightness(SETTINGS_BRIGHTNESS_DEFAULT),
          animSpeed(AnimationSpeed::NORMAL) {}

    static uint8_t clampVolume(int value) {
        if (value < SETTINGS_VOLUME_MIN) return SETTINGS_VOLUME_MIN;
        if (value > SETTINGS_VOLUME_MAX) return SETTINGS_VOLUME_MAX;
        return static_cast<uint8_t>(value);
    }

    static uint8_t clampBrightness(int value) {
        if (value < SETTINGS_BRIGHTNESS_MIN) return SETTINGS_BRIGHTNESS_MIN;
        if (value > SETTINGS_BRIGHTNESS_MAX) return SETTINGS_BRIGHTNESS_MAX;
        return static_cast<uint8_t>(value);
    }

    static AnimationSpeed clampAnimSpeed(int value) {
        if (value < SETTINGS_ANIM_SPEED_MIN) return AnimationSpeed::SLOW;
        if (value > SETTINGS_ANIM_SPEED_MAX) return AnimationSpeed::FAST;
        return static_cast<AnimationSpeed>(value);
    }

    uint8_t getDfPlayerVolume() const {
        int clamped = clampVolume(volume);
        int scaled = (clamped * SETTINGS_DFPLAYER_VOLUME_MAX + SETTINGS_DFPLAYER_ROUNDING_OFFSET) / SETTINGS_VOLUME_MAX;
        if (scaled < SETTINGS_DFPLAYER_VOLUME_MIN) return SETTINGS_DFPLAYER_VOLUME_MIN;
        if (scaled > SETTINGS_DFPLAYER_VOLUME_MAX) return SETTINGS_DFPLAYER_VOLUME_MAX;
        return static_cast<uint8_t>(scaled);
    }

    float getBrightnessScale() const {
        float scale = static_cast<float>(clampBrightness(brightness)) / static_cast<float>(SETTINGS_BRIGHTNESS_MAX);
        if (scale > SETTINGS_BRIGHTNESS_SCALE_MAX) return SETTINGS_BRIGHTNESS_SCALE_MAX;
        return scale;
    }

    float getAnimationSpeedMultiplier() const {
        switch (animSpeed) {
            case AnimationSpeed::SLOW:
                return SETTINGS_ANIM_SPEED_MULTIPLIER_SLOW;
            case AnimationSpeed::FAST:
                return SETTINGS_ANIM_SPEED_MULTIPLIER_FAST;
            case AnimationSpeed::NORMAL:
            default:
                return SETTINGS_ANIM_SPEED_MULTIPLIER_NORMAL;
        }
    }
};

#endif // SETTINGS_H
