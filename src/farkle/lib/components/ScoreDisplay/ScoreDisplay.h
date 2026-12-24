#ifndef ScoreDisplay_h
#define ScoreDisplay_h

/**
 * ScoreDisplay
 *
 * This component manages three 5-digit 7-segment displays driven by MAX7219 chips.
 * It provides a high-level API for printing numbers and clearing displays, while
 * internally tracking the state of each display to optimize hardware communication.
 *
 * Responsibilities:
 * - Initialize and configure MAX7219 display drivers.
 * - Map logical display types (At Risk, Current Player, Competition) to physical devices.
 * - Format and render integers on the 5-digit displays with right-alignment.
 * - Handle score overflow by capping values at 99,999.
 * - Implement non-blocking blinking effects by toggling intensity.
 * - Scale default and blink intensities according to the global brightness setting.
 * - Maintain an internal cache (State) of the last rendered values to skip redundant updates.
 */

#include <Arduino.h>
#include <SPI.h>

#define NUM_DISPLAY_TYPES 3
#define NUM_DEVICES 3
#define NUM_DIGITS_PER_DISPLAY 5

class ScoreDisplay {
public:
  enum class DisplayType { AT_RISK_SCORE, CURRENT_PLAYER_SCORE, COMPETITION_SCORE };

  // Hardware SPI uses predefined MOSI, SCK, so we only need csPin
  ScoreDisplay(int csPin);
  void begin();
  void addDisplay(DisplayType type, int deviceIndex);
  void print_number(int number, DisplayType type, bool blink = false);
  void clear(DisplayType type);
  void setBrightnessScale(float scale);

  struct State {
    int number = -1;
    bool blink = false;
    bool isCleared = true;
    int lastIntensity = -1;

    bool operator==(const State& other) const {
      return number == other.number &&
             blink == other.blink &&
             isCleared == other.isCleared &&
             lastIntensity == other.lastIntensity;
    }
    bool operator!=(const State& other) const { return !(*this == other); }
  };

private:
  int _csPin;
  int _deviceMap[NUM_DISPLAY_TYPES]; // Map DisplayType to deviceIndex
  State _states[NUM_DISPLAY_TYPES];
  float _brightnessScale;

  bool isValidType(DisplayType type);
  void setState(DisplayType type, int number, bool blink, bool isCleared, int lastIntensity);
  int getScaledIntensity(int baseIntensity) const;

  // Direct SPI control for MAX7219
  void max7219_write(int deviceIndex, uint8_t reg, uint8_t data);
  void max7219_setIntensity(int deviceIndex, int intensity);
  void max7219_clear(int deviceIndex);
};

#endif
