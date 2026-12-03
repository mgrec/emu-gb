#include <doctest/doctest.h>
#include "joypad.h"

// In FF00, 0 means "pressed" and 0 in bit 4 / bit 5 means "this group is selected".

TEST_CASE("Joypad: nothing pressed reads 1s in the low 4 bits") {
    Joypad joypad;
    CHECK(joypad.read() == 0xFF); // bits 6-7 always 1, nothing selected, nothing pressed
    joypad.write(0x20);           // the arrows
    CHECK(joypad.read() == 0xEF);
    joypad.write(0x10); // the action buttons
    CHECK(joypad.read() == 0xDF);
}

TEST_CASE("Joypad: the game reads the group it selected, pressed buttons read 0") {
    Joypad joypad;
    joypad.set_buttons(0x04, 0x09); // up; A and Start
    joypad.write(0x20);             // like Pokemon Red at 015F: arrows first
    CHECK(joypad.read() == 0xEB);   // bit 2 (up) is 0
    joypad.write(0x10);             // then the action buttons
    CHECK(joypad.read() == 0xD6);   // bits 0 (A) and 3 (Start) are 0
    joypad.write(0x30);             // no group: nothing reads as pressed
    CHECK(joypad.read() == 0xFF);
}

TEST_CASE("Joypad: only bits 4 and 5 of a write count") {
    Joypad joypad;
    joypad.set_buttons(0x01, 0x00); // right
    joypad.write(0xEF);             // garbage in the other bits, bit 4 = 0: arrows
    CHECK(joypad.read() == 0xEE);
}

TEST_CASE("Joypad: releasing a key reads 1 again") {
    Joypad joypad;
    joypad.write(0x20);
    joypad.set_buttons(0x08, 0x00); // down
    CHECK((joypad.read() & 0x08) == 0);
    joypad.set_buttons(0x00, 0x00);
    CHECK((joypad.read() & 0x08) != 0);
}
