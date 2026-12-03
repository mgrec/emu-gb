#pragma once
#include <cstdint>

class Joypad {
public:
    uint8_t read() const;      // FF00 as the game reads it: 0 = pressed
    void write(uint8_t value); // the game picks a group: bit 4 = 0 arrows, bit 5 = 0 actions
    void set_buttons(uint8_t new_directions, uint8_t new_actions); // the keyboard, 1 = pressed

private:
    uint8_t select = 0x30;  // bits 4 and 5 written by the game (0 = group selected)
    uint8_t directions = 0; // 1 = pressed: bit 0 right, 1 left, 2 up, 3 down
    uint8_t actions = 0;    // 1 = pressed: bit 0 A, 1 B, 2 Select, 3 Start
};
