#include "joypad.h"

uint8_t Joypad::read() const {
    uint8_t pressed = 0;
    if ((select & 0x10) == 0) {
        pressed = pressed | directions;
    }
    if ((select & 0x20) == 0) {
        pressed = pressed | actions;
    }

    return 0xC0 | select | (~pressed & 0x0F);
}

void Joypad::write(uint8_t value) { select = value & 0x30; }

void Joypad::set_buttons(uint8_t new_directions, uint8_t new_actions) {
    directions = new_directions;
    actions = new_actions;
}
