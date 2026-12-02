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

// --- Drawing the background ---------------------------------------------------

namespace {
const uint32_t lightest = 0xFF9BBC0F;
const uint32_t light = 0xFF8BAC0F;
const uint32_t dark = 0xFF306230;
const uint32_t darkest = 0xFF0F380F;

// Tile 1 (8010-801F): row 0 is 3C / 7E, which gives the colors 0 2 3 3 3 3 2 0;
// row 1 is FF / 00, all color 1. The other rows stay 0.
void put_test_tile(Ppu& ppu) {
    ppu.write_vram(0x8010, 0x3C);
    ppu.write_vram(0x8011, 0x7E);
    ppu.write_vram(0x8012, 0xFF);
    ppu.write_vram(0x8013, 0x00);
}
} // namespace

TEST_CASE("PPU: a tile row becomes 8 pixels through the palette") {
    Ppu ppu;
    put_test_tile(ppu);
    ppu.write_vram(0x9800, 0x01); // top-left cell of the map: tile 1
    ppu.write(0xFF47, 0xE4);      // Pokemon Red's palette: color n -> shade n
    ppu.tick(456);                // line 0 is finished: it is drawn
    const uint32_t* frame = ppu.frame();
    const uint32_t expected[8] = {lightest, dark,    darkest, darkest,
                                  darkest,  darkest, dark,    lightest};
    for (int x = 0; x < 8; x++) {
        CAPTURE(x);
        CHECK(frame[x] == expected[x]);
    }
    CHECK(frame[8] == lightest); // the next cell holds tile 0, which is empty
    ppu.tick(456);               // line 1: tile row 1, all color 1
    CHECK(frame[160 + 0] == light);
    CHECK(frame[160 + 7] == light);
    CHECK(frame[160 + 8] == lightest);
}

TEST_CASE("PPU: BGP decides the shade of each color") {
    Ppu ppu;
    put_test_tile(ppu);
    ppu.write_vram(0x9800, 0x01);
    // 0xFC is the boot ROM's palette: 11 11 11 00, color 0 -> lightest, others -> darkest
    ppu.tick(456 * 2);
    const uint32_t* frame = ppu.frame();
    CHECK(frame[0] == lightest);  // color 0
    CHECK(frame[1] == darkest);   // color 2
    CHECK(frame[160] == darkest); // color 1
    ppu.write(0xFF47, 0x1B);      // 00 01 10 11: reversed, color n -> shade 3 - n
    ppu.tick(456 * 154);          // one whole image later, lines 0 and 1 again
    CHECK(frame[0] == darkest);
    CHECK(frame[1] == light);
    CHECK(frame[160] == dark);
}

TEST_CASE("PPU: the map cell gives the tile, row after row of 32 cells") {
    Ppu ppu;
    put_test_tile(ppu);
    ppu.write(0xFF47, 0xE4);
    ppu.write_vram(0x9800 + 1 * 32 + 3, 0x01); // map row 1, column 3: screen x 24-31, lines 8-15
    ppu.tick(456 * 10);
    const uint32_t* frame = ppu.frame();
    CHECK(frame[8 * 160 + 24] == lightest);
    CHECK(frame[8 * 160 + 25] == dark);
    CHECK(frame[9 * 160 + 24] == light);
    CHECK(frame[0 * 160 + 25] == lightest); // map row 0 is empty
}

TEST_CASE("PPU: SCX and SCY scroll the background, and the map wraps around") {
    Ppu ppu;
    put_test_tile(ppu);
    ppu.write(0xFF47, 0xE4);
    ppu.write_vram(0x9800 + 1 * 32 + 1, 0x01); // map row 1, column 1: plan pixels (8-15, 8-15)
    ppu.write(0xFF43, 8);                      // SCX: the screen starts 8 pixels to the right
    ppu.write(0xFF42, 8);                      // SCY: and 8 pixels down
    ppu.tick(456);
    const uint32_t* frame = ppu.frame();
    CHECK(frame[0] == lightest); // plan (8, 8): tile 1, row 0, pixel 0
    CHECK(frame[1] == dark);     // plan (9, 8)
    CHECK(frame[8] == lightest); // plan (16, 8): the next cell, empty

    Ppu wrap;
    put_test_tile(wrap);
    wrap.write(0xFF47, 0xE4);
    wrap.write_vram(0x9800, 0x01); // map row 0, column 0
    wrap.write(0xFF43, 252);       // screen x 4 -> plan x 256, which wraps to 0
    wrap.tick(456);
    CHECK(wrap.frame()[4] == lightest); // plan (0, 0): pixel 0 of tile 1
    CHECK(wrap.frame()[5] == dark);     // plan (1, 0)
}

TEST_CASE("PPU: VBlank lines draw nothing") {
    Ppu ppu;
    ppu.write(0xFF47, 0xE4);
    ppu.tick(456 * 154 * 2); // two whole images: lines 144-153 must not write past the frame
    CHECK(ppu.ly() == 0);
}
