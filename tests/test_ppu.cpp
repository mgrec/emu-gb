#include <doctest/doctest.h>
#include "ppu.h"

TEST_CASE("PPU: LY starts at line 0") {
    Ppu ppu;
    CHECK(ppu.ly() == 0);
}

TEST_CASE("PPU: LY moves to the next line every 456 cycles") {
    Ppu ppu;
    ppu.tick(455);
    CHECK(ppu.ly() == 0); // one cycle short
    ppu.tick(1);
    CHECK(ppu.ly() == 1);
    for (int i = 0; i < 114; i++) {
        ppu.tick(4); // 114 instructions of 4 cycles = 456 cycles
    }
    CHECK(ppu.ly() == 2);
    ppu.tick(456 * 3);
    CHECK(ppu.ly() == 5); // several lines in one tick
}

TEST_CASE("PPU: VBlank rings once, when LY becomes 144") {
    Ppu ppu;
    for (int line = 1; line <= 143; line++) {
        CAPTURE(line);
        CHECK_FALSE(ppu.tick(456)); // the visible lines: no ring
    }
    CHECK(ppu.ly() == 143);
    CHECK(ppu.tick(456)); // 143 -> 144: VBlank starts
    CHECK(ppu.ly() == 144);
    for (int line = 145; line <= 153; line++) {
        CAPTURE(line);
        CHECK_FALSE(ppu.tick(456)); // the rest of VBlank: no second ring
    }
    CHECK(ppu.ly() == 153);
}

TEST_CASE("PPU: after line 153, LY goes back to 0 and a new image starts") {
    Ppu ppu;
    ppu.tick(456 * 153);
    CHECK(ppu.ly() == 153);
    CHECK_FALSE(ppu.tick(456));
    CHECK(ppu.ly() == 0);
    CHECK(ppu.tick(456 * 144)); // the next image rings too
    CHECK(ppu.ly() == 144);
}

TEST_CASE("PPU: one image takes 70224 cycles, about 60 images per second") {
    Ppu ppu;
    int rings = 0;
    for (int i = 0; i < 4194304 / 4; i++) { // one second of 4-cycle instructions
        if (ppu.tick(4)) {
            rings++;
        }
    }
    CHECK(rings == 59); // 4194304 / 70224 = 59.7 images per second
}
