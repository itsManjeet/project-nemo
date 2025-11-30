#pragma once

#include <IRremote.hpp>

// Maximum number of keys that can be registered
constexpr int MAX_KEYS = 20;

// Key state structure
struct KeyState {
  String name;        // Key name (e.g., "POWER", "VOL_UP")
  uint32_t code;      // IR code
  bool active;        // Is registered
  bool pressed;       // Currently pressed
  bool justPressed;   // Pressed this frame
  bool justReleased;  // Released this frame
  bool held;          // Held down
  unsigned long pressTime;
  unsigned long lastRepeatTime;
};

// Generic IR Input Manager Class
class InputManager {
 private:
  int irPin;
  KeyState keys[MAX_KEYS];
  int keyCount;
  unsigned long holdThreshold;
  unsigned long repeatInterval;
  unsigned long releaseTimeout;

 public:
  InputManager() {
    irPin = -1;
    keyCount = 0;
    holdThreshold = 500;
    repeatInterval = 150;
    releaseTimeout = 300;
  }

  // Initialize with IR receiver pin
  void begin(int pin) {
    irPin = pin;
    IrReceiver.begin(irPin, ENABLE_LED_FEEDBACK);
    Serial.print(F("IR Input Manager initialized on pin "));
    Serial.println(irPin);
  }

  // Register a new key
  bool registerKey(String name, uint32_t code) {
    if (keyCount >= MAX_KEYS) {
      Serial.println(F("Error: Maximum keys reached"));
      return false;
    }

    keys[keyCount].name = name;
    keys[keyCount].code = code;
    keys[keyCount].active = true;
    keys[keyCount].pressed = false;
    keys[keyCount].justPressed = false;
    keys[keyCount].justReleased = false;
    keys[keyCount].held = false;
    keys[keyCount].pressTime = 0;
    keys[keyCount].lastRepeatTime = 0;

    Serial.print(F("Registered key: "));
    Serial.print(name);
    Serial.print(F(" -> 0x"));
    Serial.println(code, HEX);

    keyCount++;
    return true;
  }

  // Unregister a key by name
  bool unregisterKey(String name) {
    for (int i = 0; i < keyCount; i++) {
      if (keys[i].name == name) {
        keys[i].active = false;
        return true;
      }
    }
    return false;
  }

  // Configure timing parameters
  void setHoldThreshold(unsigned long ms) { holdThreshold = ms; }

  void setRepeatInterval(unsigned long ms) { repeatInterval = ms; }

  void setReleaseTimeout(unsigned long ms) { releaseTimeout = ms; }

  // Update input states - call this every loop
  void update() {
    // Reset transient states
    for (int i = 0; i < keyCount; i++) {
      if (keys[i].active) {
        keys[i].justPressed = false;
        keys[i].justReleased = false;
      }
    }

    // Check for IR data
    if (IrReceiver.decode()) {
      uint32_t code = IrReceiver.decodedIRData.decodedRawData;

      if (IrReceiver.decodedIRData.flags & IRDATA_FLAGS_IS_REPEAT) {
        // Handle repeat for held keys
        for (int i = 0; i < keyCount; i++) {
          if (keys[i].active && keys[i].pressed) {
            unsigned long elapsed = millis() - keys[i].pressTime;

            if (elapsed >= holdThreshold) {
              keys[i].held = true;
            }

            if (millis() - keys[i].lastRepeatTime >= repeatInterval) {
              keys[i].lastRepeatTime = millis();
            }
          }
        }
      } else {
        // New button press
        int keyIndex = findKeyByCode(code);

        if (keyIndex != -1) {
          if (!keys[keyIndex].pressed) {
            keys[keyIndex].pressed = true;
            keys[keyIndex].justPressed = true;
            keys[keyIndex].pressTime = millis();
            keys[keyIndex].lastRepeatTime = millis();
          }
        }
      }

      IrReceiver.resume();
    }

    // Check for releases (timeout-based)
    for (int i = 0; i < keyCount; i++) {
      if (keys[i].active && keys[i].pressed) {
        if (millis() - keys[i].lastRepeatTime > releaseTimeout) {
          keys[i].pressed = false;
          keys[i].justReleased = true;
          keys[i].held = false;
        }
      }
    }
  }

  // Query functions
  bool isKeyPressed(String name) {
    int idx = findKeyByName(name);
    if (idx != -1) {
      if (keys[idx].pressed) {
        keys[idx].pressed = false;
        return true;
      }
    }
    return false;
  }

  bool isKeyDown(String name) {
    int idx = findKeyByName(name);
    return (idx != -1) ? keys[idx].justPressed : false;
  }

  bool isKeyUp(String name) {
    int idx = findKeyByName(name);
    return (idx != -1) ? keys[idx].justReleased : false;
  }

  bool isKeyHeld(String name) {
    int idx = findKeyByName(name);
    if (idx != -1) {
      if (keys[idx].held) {
        keys[idx].held = false;
        return true;
      }
    }
    return false;
  }

  int getActiveKeyCount() {
    int count = 0;
    for (int i = 0; i < keyCount; i++) {
      if (keys[i].active && keys[i].pressed) {
        count++;
      }
    }
    return count;
  }

  // Get all active keys (pressed right now)
  int getActiveKeys(String* buffer, int bufferSize) {
    int count = 0;
    for (int i = 0; i < keyCount && count < bufferSize; i++) {
      if (keys[i].active && keys[i].pressed) {
        buffer[count] = keys[i].name;
        count++;
      }
    }
    return count;
  }

  // Get all keys that were just pressed
  int getKeysDown(String* buffer, int bufferSize) {
    int count = 0;
    for (int i = 0; i < keyCount && count < bufferSize; i++) {
      if (keys[i].active && keys[i].justPressed) {
        buffer[count] = keys[i].name;
        count++;
      }
    }
    return count;
  }

  // Get all held keys
  int getHeldKeys(String* buffer, int bufferSize) {
    int count = 0;
    for (int i = 0; i < keyCount && count < bufferSize; i++) {
      if (keys[i].active && keys[i].held) {
        buffer[count] = keys[i].name;
        count++;
      }
    }
    return count;
  }

  // Get registered key count
  int getKeyCount() { return keyCount; }

  // Print all registered keys
  void printKeys() {
    Serial.println(F("\n=== Registered Keys ==="));
    for (int i = 0; i < keyCount; i++) {
      if (keys[i].active) {
        Serial.print(keys[i].name);
        Serial.print(F(" -> 0x"));
        Serial.println(keys[i].code, HEX);
      }
    }
    Serial.println(F("=====================\n"));
  }

  // Debug: print current state
  void printState() {
    Serial.println(F("\n=== Key States ==="));
    for (int i = 0; i < keyCount; i++) {
      if (keys[i].active) {
        Serial.print(keys[i].name);
        Serial.print(F(": "));
        if (keys[i].pressed) Serial.print(F("PRESSED "));
        if (keys[i].held) Serial.print(F("HELD "));
        if (keys[i].justPressed) Serial.print(F("DOWN "));
        if (keys[i].justReleased) Serial.print(F("UP "));
        Serial.println();
      }
    }
    Serial.println(F("==================\n"));
  }

 private:
  int findKeyByName(String name) {
    for (int i = 0; i < keyCount; i++) {
      if (keys[i].active && keys[i].name == name) {
        return i;
      }
    }
    return -1;
  }

  int findKeyByCode(uint32_t code) {
    for (int i = 0; i < keyCount; i++) {
      if (keys[i].active && keys[i].code == code) {
        return i;
      }
    }
    return -1;
  }
};
