#include "ControlPad.h"
#include <stdlib.h> // for abs

// Singleton instance for Interrupt Service Routine
static ControlPad* instance = nullptr;

// Interrupt handler wrapper
static void encoderInterruptHandler() {
  if (instance) {
    instance->handleInterrupt();
  }
}

ControlPad::ControlPad() {
  instance = this;
  // State initialization only, no hardware calls here!
  _lastAction = ButtonAction::NONE;
  _encoderDelta = 0;
  _old_AB = 0x03; // Default HIGH/HIGH

  _lastBusState = 0;
  _stableBusState = 0;
  _lastBusDebounceTime = 0;

  _selectButtonState = HIGH;
  _lastSelectButtonState = HIGH;
  _lastSelectDebounceTime = 0;

  _clearPressed = false;
  _clearHoldFired = false;
  _suppressClearUntilIdle = false;
  _clearPressStartTime = 0;
}

void ControlPad::begin() {
  initializeHardware();
}

void ControlPad::initializeHardware() {
  pinMode(CONTROL_PAD_BUS_0_PIN, INPUT_PULLUP);
  pinMode(CONTROL_PAD_BUS_1_PIN, INPUT_PULLUP);
  pinMode(CONTROL_PAD_BUS_2_PIN, INPUT_PULLUP);
  pinMode(SELECT_PIN, INPUT_PULLUP);
  pinMode(ENCODER_PIN_A, INPUT_PULLUP);
  pinMode(ENCODER_PIN_B, INPUT_PULLUP);
  pinMode(CURRENT_PLAYER_TOGGLE_PIN, INPUT_PULLUP);

  // Attach Interrupts
  attachInterrupt(digitalPinToInterrupt(ENCODER_PIN_A), encoderInterruptHandler, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENCODER_PIN_B), encoderInterruptHandler, CHANGE);
}

void ControlPad::handleInterrupt() {
  static const int8_t KNOB_DIR[] = {
    0, -1,  1,  0,
    1,  0,  0, -1,
   -1,  0,  0,  1,
    0,  1, -1,  0
  };

  _old_AB <<= 2;
  _old_AB |= ( (digitalRead(ENCODER_PIN_A) << 1) | digitalRead(ENCODER_PIN_B) );
  _encoderDelta += KNOB_DIR[_old_AB & 0x0F];
}

ButtonAction ControlPad::mapBusStateToAction(uint8_t state) {
    switch (state) {
        case 1: return ButtonAction::CLEAR;
        case 2: return ButtonAction::FARKLE;
        case 3: return ButtonAction::PLUS_500;
        case 4: return ButtonAction::BANK;
        case 5: return ButtonAction::UNDO;
        case 6: return ButtonAction::PLUS_100;
        case 7: return ButtonAction::PLUS_50;
        case 0:
        default:
            return ButtonAction::NONE;
    }
}

ButtonAction ControlPad::checkBusInput() {
    uint8_t bit0 = digitalRead(CONTROL_PAD_BUS_0_PIN) == LOW ? 1 : 0;
    uint8_t bit1 = digitalRead(CONTROL_PAD_BUS_1_PIN) == LOW ? 1 : 0;
    uint8_t bit2 = digitalRead(CONTROL_PAD_BUS_2_PIN) == LOW ? 1 : 0;

    uint8_t currentBusState = (bit2 << 2) | (bit1 << 1) | bit0;

    if (currentBusState != _lastBusState) {
        _lastBusDebounceTime = millis();
    }

    if ((millis() - _lastBusDebounceTime) > DEBOUNCE_DELAY) {
        if (currentBusState != _stableBusState) {
            _stableBusState = currentBusState;
        }
    }

    _lastBusState = currentBusState;

    return mapBusStateToAction(_stableBusState);
}

ButtonAction ControlPad::checkSelectInput() {
    int reading = digitalRead(SELECT_PIN);

    if (reading != _lastSelectButtonState) {
        _lastSelectDebounceTime = millis();
    }

    if ((millis() - _lastSelectDebounceTime) > DEBOUNCE_DELAY) {
        if (reading != _selectButtonState) {
            _selectButtonState = reading;
        }
    }

    _lastSelectButtonState = reading;

    if (_selectButtonState == LOW) {
        return ButtonAction::SELECT;
    }

    return ButtonAction::NONE;
}

ScoreDisplayMode ControlPad::readScoreDisplayMode() {
    if (digitalRead(CURRENT_PLAYER_TOGGLE_PIN) == LOW) {
        return ScoreDisplayMode::PENDING;
    }
    return ScoreDisplayMode::BANKED;
}

int ControlPad::processEncoderRotation() {
    noInterrupts();
    int rawDelta = _encoderDelta;
    _encoderDelta = 0;
    interrupts();

    // Standard encoders (KY-040) have 4 pulses per physical click (detent)
    int rotationDelta = rawDelta / 4;

    // If we didn't reach a full click, we need to preserve the remainder
    // to prevent "dead zones" where slow turning does nothing.
    static int fractionalPulses = 0;
    fractionalPulses += (rawDelta % 4);

    if (abs(fractionalPulses) >= 4) {
        rotationDelta += (fractionalPulses / 4);
        fractionalPulses %= 4;
    }

    return rotationDelta;
}

ButtonAction ControlPad::applyAutoRepeatFilter(ButtonAction currentAction) {
    if (_lastAction == currentAction) {
        return ButtonAction::NONE;
    }
    _lastAction = currentAction;
    return currentAction;
}

ButtonAction ControlPad::processClearHold(ButtonAction rawAction, bool& suppressRotation) {
    if (rawAction == ButtonAction::CLEAR) {
        suppressRotation = true;
        if (_suppressClearUntilIdle) {
            return ButtonAction::NONE;
        }
        if (!_clearPressed) {
            _clearPressed = true;
            _clearHoldFired = false;
            _clearPressStartTime = millis();
            return ButtonAction::NONE;
        }
        if (!_clearHoldFired && (millis() - _clearPressStartTime) >= CLEAR_HOLD_DURATION_MS) {
            _clearHoldFired = true;
            return ButtonAction::MAIN_MENU;
        }
        return ButtonAction::NONE;
    }

    if (rawAction == ButtonAction::NONE) {
        _suppressClearUntilIdle = false;
        if (_clearPressed) {
            bool emitShortClear = !_clearHoldFired;
            _clearPressed = false;
            _clearHoldFired = false;
            if (emitShortClear) {
                suppressRotation = true;
                return ButtonAction::CLEAR;
            }
        }
        return ButtonAction::NONE;
    }

    // Any other active button (e.g., UNDO chord or SELECT) cancels a pending CLEAR
    // and suppresses CLEAR re-arming until the controls return to NONE.
    _clearPressed = false;
    _clearHoldFired = false;
    _suppressClearUntilIdle = true;
    suppressRotation = true;
    return rawAction;
}

GameInput ControlPad::read() {
    GameInput input;
    input.action = ButtonAction::NONE;
    input.rotationDelta = 0;

    input.scoreDisplayMode = readScoreDisplayMode();

    // 1. Check Select Button Priority
    ButtonAction rawAction = checkSelectInput();

    // 2. Check Bus Input (if no select action)
    if (rawAction == ButtonAction::NONE) {
        rawAction = checkBusInput();
    }

    // 3. Handle dual-function CLEAR (release-edge short CLEAR, 2s hold MAIN_MENU)
    bool suppressRotation = false;
    input.action = processClearHold(rawAction, suppressRotation);

    // 4. Process Action or Rotation
    if (suppressRotation) {
        // Suppress rotation and reset delta
        noInterrupts();
        _encoderDelta = 0;
        interrupts();
        input.rotationDelta = 0;

        // Auto-repeat filtering applies only to leading-edge non-CLEAR buttons
        if (rawAction != ButtonAction::CLEAR && rawAction != ButtonAction::NONE) {
            input.action = applyAutoRepeatFilter(input.action);
        } else {
            _lastAction = ButtonAction::NONE;
        }
    } else {
        // No action, process rotation
        input.rotationDelta = processEncoderRotation();

        // Reset last action if button released (meaning no action detected this frame)
        _lastAction = ButtonAction::NONE;
    }

    return input;
}
