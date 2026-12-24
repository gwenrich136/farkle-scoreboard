#ifndef MOCK_SCORE_DISPLAY_H
#define MOCK_SCORE_DISPLAY_H

#include <map>

class ScoreDisplay {
public:
    enum class DisplayType { AT_RISK_SCORE, CURRENT_PLAYER_SCORE, COMPETITION_SCORE };

    std::map<DisplayType, int> captured_numbers;
    std::map<DisplayType, bool> captured_blinks;
    std::map<DisplayType, bool> cleared_displays;
    std::map<DisplayType, int> device_map;
    float captured_brightnessScale = 1.0f;
    bool setBrightnessScale_called = false;
    int setBrightnessScale_callCount = 0;

    ScoreDisplay(int csPin);
    void begin();
    void addDisplay(DisplayType type, int deviceIndex);
    void print_number(int number, DisplayType type, bool blink = false);
    void clear(DisplayType type);
    void setBrightnessScale(float scale);
};

#endif // MOCK_SCORE_DISPLAY_H
