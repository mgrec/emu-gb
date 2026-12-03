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

TEST_CASE("PPU: LCDC bit 3 picks the background map, 9800 or 9C00") {
    Ppu ppu;
    put_test_tile(ppu);
    ppu.write(0xFF47, 0xE4);
    ppu.write_vram(0x9C00, 0x01); // tile 1 in the second map only
    ppu.tick(456);
    CHECK(ppu.frame()[1] == lightest); // bit 3 off: map 9800, still empty
    ppu.write(0xFF40, 0x99);           // 0x91 + bit 3
    ppu.tick(456 * 154);               // one whole image later, line 0 again
    CHECK(ppu.frame()[1] == dark);     // map 9C00: tile 1, row 0, pixel 1
}

TEST_CASE("PPU: LCDC bit 4 off numbers the tiles from -128 to 127 around 9000") {
    Ppu ppu;
    ppu.write(0xFF47, 0xE4);
    ppu.write(0xFF40, 0x81);      // like 0x91 but bit 4 off: the "8800" layout
    ppu.write_vram(0x9010, 0xFF); // tile 1 is now at 9000 + 1 * 16: row 0 all color 1
    ppu.write_vram(0x8800, 0x00); // tile 0x80 (-128) is at 8800: row 0 all color 2
    ppu.write_vram(0x8801, 0xFF);
    ppu.write_vram(0x8010, 0x55); // what tile 1 would be in the "8000" layout: must not show
    ppu.write_vram(0x9800, 0x01);
    ppu.write_vram(0x9801, 0x80);
    ppu.tick(456);
    const uint32_t* frame = ppu.frame();
    CHECK(frame[0] == light); // tile 1 read from 9010
    CHECK(frame[1] == light);
    CHECK(frame[8] == dark);      // tile 0x80 read from 8800 (-128 * 16 before 9000)
    CHECK(frame[16] == lightest); // tile 0 is at 9000 here, and it is empty
}

TEST_CASE("PPU: the window covers the background from (WX - 7, WY), without scrolling") {
    Ppu ppu;
    put_test_tile(ppu);
    ppu.write(0xFF47, 0xE4);
    ppu.write(0xFF40, 0xF1);      // 0x91 + bit 5 (window on) + bit 6 (window map 9C00)
    ppu.write_vram(0x9C00, 0x01); // first cell of the window's map: tile 1
    ppu.write(0xFF4A, 2);         // WY: the window starts at line 2
    ppu.write(0xFF4B, 7 + 8);     // WX: and at column 8
    ppu.write(0xFF42, 8);         // SCY and SCX move the background, not the window
    ppu.write(0xFF43, 8);
    ppu.tick(456 * 3); // lines 0, 1 and 2
    const uint32_t* frame = ppu.frame();
    CHECK(frame[1 * 160 + 9] == lightest); // line 1: above the window
    CHECK(frame[2 * 160 + 7] == lightest); // line 2, column 7: left of the window
    const uint32_t expected[8] = {lightest, dark,    darkest, darkest,
                                  darkest,  darkest, dark,    lightest};
    for (int x = 0; x < 8; x++) {
        CAPTURE(x);
        CHECK(frame[2 * 160 + 8 + x] == expected[x]); // tile 1, row 0
    }
}

TEST_CASE("PPU: the window's line counter only moves on lines where it is drawn") {
    Ppu ppu;
    put_test_tile(ppu);
    ppu.write_vram(0x8014, 0x00); // tile 1, row 2: all color 2
    ppu.write_vram(0x8015, 0xFF);
    ppu.write(0xFF47, 0xE4);
    ppu.write(0xFF40, 0xB1); // 0x91 + bit 5: window on, map 9800
    ppu.write_vram(0x9800, 0x01);
    ppu.write(0xFF4A, 0);   // WY = 0
    ppu.write(0xFF4B, 7);   // WX = 7: column 0
    ppu.tick(456 * 2);      // lines 0 and 1 draw window rows 0 and 1
    ppu.write(0xFF4B, 200); // hide the window (off the right edge) for line 2
    ppu.tick(456);
    ppu.write(0xFF4B, 7); // show it again for line 3
    ppu.tick(456);
    const uint32_t* frame = ppu.frame();
    CHECK(frame[1 * 160] == light); // line 1: window row 1, all color 1
    CHECK(frame[3 * 160] == dark);  // line 3: window row 2, not row 3
}

TEST_CASE("PPU: the window stays hidden while LCDC bit 5 is off") {
    Ppu ppu;
    put_test_tile(ppu);
    ppu.write(0xFF47, 0xE4);
    ppu.write(0xFF40, 0xD1); // 0x91 + bit 6 only: window map 9C00, but window off
    ppu.write_vram(0x9C00, 0x01);
    ppu.write(0xFF4B, 7);
    ppu.tick(456);
    CHECK(ppu.frame()[1] == lightest); // the background (empty map 9800) shows
}

TEST_CASE("PPU: LCDC bit 0 off blanks the background and the window") {
    Ppu ppu;
    put_test_tile(ppu);
    ppu.write_vram(0x9800, 0x01);
    ppu.write(0xFF47, 0x1B); // reversed palette: color 0 would be the darkest
    ppu.write(0xFF40, 0xB0); // 0x91 + window on, but bit 0 off
    ppu.write(0xFF4B, 7);
    ppu.tick(456);
    const uint32_t* frame = ppu.frame();
    for (int x = 0; x < 160; x++) {
        CAPTURE(x);
        CHECK(frame[x] == lightest); // always the lightest shade, whatever BGP says
    }
}

TEST_CASE("PPU: LCDC bit 7 off stops the screen at line 0, without VBlank") {
    Ppu ppu;
    ppu.tick(456 * 5);
    CHECK(ppu.ly() == 5);
    ppu.write(0xFF40, 0x11);          // screen off, like Blargg's tests do
    CHECK_FALSE(ppu.tick(70224 * 2)); // two images' worth of cycles: no ring
    CHECK(ppu.ly() == 0);
    ppu.write(0xFF40, 0x91); // screen on again: it starts over from line 0
    ppu.tick(455);
    CHECK(ppu.ly() == 0);
    ppu.tick(1);
    CHECK(ppu.ly() == 1);
    CHECK(ppu.tick(456 * 143)); // and VBlank rings again at line 144
}

// --- Sprites ----------------------------------------------------------------

namespace {
// One OAM entry: screen position + 16 / + 8, tile number, options
void set_sprite(Ppu& ppu, int index, int y, int x, uint8_t tile, uint8_t options) {
    uint16_t address = static_cast<uint16_t>(0xFE00 + index * 4);
    ppu.write_oam(address, static_cast<uint8_t>(y));
    ppu.write_oam(static_cast<uint16_t>(address + 1), static_cast<uint8_t>(x));
    ppu.write_oam(static_cast<uint16_t>(address + 2), tile);
    ppu.write_oam(static_cast<uint16_t>(address + 3), options);
}

// Tile 3 (8030-803F): only its top-left pixel is colored (color 1)
void put_corner_tile(Ppu& ppu) {
    ppu.write_vram(0x8030, 0x80);
    ppu.write_vram(0x8031, 0x00);
}

// A PPU with sprites on, the normal palettes and test tiles 1 and 3
void setup_sprites(Ppu& ppu) {
    put_test_tile(ppu);
    put_corner_tile(ppu);
    ppu.write(0xFF40, 0x93); // 0x91 + bit 1: sprites on, 8x8
    ppu.write(0xFF47, 0xE4);
    ppu.write(0xFF48, 0xE4); // OBP0: color n -> shade n
    ppu.write(0xFF49, 0x1B); // OBP1: reversed, color n -> shade 3 - n
}

// Draws line `target` (and every line before it)
void draw_until(Ppu& ppu, int target) { ppu.tick(456 * (target + 1)); }
} // namespace

TEST_CASE("PPU sprites: drawn at (X - 8, Y - 16), color 0 is transparent") {
    Ppu ppu;
    setup_sprites(ppu);
    set_sprite(ppu, 0, 16 + 4, 8 + 10, 0x01, 0x00); // tile 1 at screen (10, 4)
    draw_until(ppu, 4);
    const uint32_t* frame = ppu.frame();
    CHECK(frame[4 * 160 + 10] == lightest); // color 0: transparent, the (empty) background shows
    CHECK(frame[4 * 160 + 11] == dark);     // color 2
    CHECK(frame[4 * 160 + 12] == darkest);  // color 3
    CHECK(frame[3 * 160 + 11] == lightest); // the line above the sprite
}

TEST_CASE("PPU sprites: transparent pixels let a dark background show") {
    Ppu ppu;
    setup_sprites(ppu);
    ppu.write_vram(0x8020, 0xFF); // tile 2, row 0: all color 3
    ppu.write_vram(0x8021, 0xFF);
    ppu.write_vram(0x9800, 0x02);
    set_sprite(ppu, 0, 16, 8, 0x01, 0x00);
    draw_until(ppu, 0);
    CHECK(ppu.frame()[0] == darkest); // sprite color 0: the background's color 3 shows
    CHECK(ppu.frame()[1] == dark);    // sprite color 2 on top
}

TEST_CASE("PPU sprites: flipped horizontally and vertically") {
    Ppu ppu;
    setup_sprites(ppu);
    set_sprite(ppu, 0, 16, 8, 0x03, 0x20);      // X flip: the corner goes to the right
    set_sprite(ppu, 1, 16, 8 + 20, 0x03, 0x40); // Y flip: the corner goes to the bottom
    draw_until(ppu, 7);
    const uint32_t* frame = ppu.frame();
    CHECK(frame[0] == lightest);
    CHECK(frame[7] == light);
    CHECK(frame[20] == lightest);        // row 0 of the Y-flipped sprite is the tile's row 7
    CHECK(frame[7 * 160 + 20] == light); // and its row 7 is the tile's row 0
}

TEST_CASE("PPU sprites: option bit 4 picks OBP1") {
    Ppu ppu;
    setup_sprites(ppu);
    set_sprite(ppu, 0, 16, 8, 0x01, 0x10);
    draw_until(ppu, 0);
    CHECK(ppu.frame()[1] == light);    // color 2 through the reversed OBP1
    CHECK(ppu.frame()[2] == lightest); // color 3 through the reversed OBP1
}

TEST_CASE("PPU sprites: option bit 7 hides the sprite behind background colors 1-3") {
    Ppu ppu;
    setup_sprites(ppu);
    ppu.write_vram(0x8040, 0x0F); // tile 4, row 0: left half color 0, right half color 1
    ppu.write_vram(0x8041, 0x00);
    ppu.write_vram(0x9800, 0x04);
    ppu.write_vram(0x8050, 0xFF); // tile 5, row 0: all color 3
    ppu.write_vram(0x8051, 0xFF);
    set_sprite(ppu, 0, 16, 8, 0x05, 0x80); // behind the background
    draw_until(ppu, 0);
    CHECK(ppu.frame()[0] == darkest); // background color 0: the sprite shows
    CHECK(ppu.frame()[4] == light);   // background color 1: the background stays
}

TEST_CASE("PPU sprites: when they overlap, the smaller X wins, then the first in OAM") {
    Ppu ppu;
    setup_sprites(ppu);
    ppu.write_vram(0x8050, 0xFF); // tile 5, row 0: all color 3
    ppu.write_vram(0x8051, 0xFF);
    ppu.write_vram(0x8060, 0xFF); // tile 6, row 0: all color 1
    ppu.write_vram(0x8061, 0x00);
    set_sprite(ppu, 0, 16, 8 + 4, 0x05, 0x00); // later X, first in OAM
    set_sprite(ppu, 1, 16, 8 + 0, 0x06, 0x00); // smaller X: wins where they overlap
    set_sprite(ppu, 2, 16, 8 + 40, 0x06, 0x00);
    set_sprite(ppu, 3, 16, 8 + 40, 0x05, 0x00); // same X as sprite 2: sprite 2 wins
    draw_until(ppu, 0);
    const uint32_t* frame = ppu.frame();
    CHECK(frame[5] == light);   // sprites 0 and 1 overlap: sprite 1 (X 0) wins
    CHECK(frame[9] == darkest); // only sprite 0
    CHECK(frame[40] == light);  // sprites 2 and 3: sprite 2 wins
}

TEST_CASE("PPU sprites: at most 10 per line, the first ones in OAM") {
    Ppu ppu;
    setup_sprites(ppu);
    ppu.write_vram(0x8050, 0xFF); // tile 5, row 0: all color 3
    ppu.write_vram(0x8051, 0xFF);
    for (int i = 0; i < 11; i++) {
        set_sprite(ppu, i, 16, 8 + i * 10, 0x05, 0x00);
    }
    draw_until(ppu, 0);
    CHECK(ppu.frame()[90] == darkest);   // the 10th sprite
    CHECK(ppu.frame()[100] == lightest); // the 11th is not drawn
}

TEST_CASE("PPU sprites: hidden while LCDC bit 1 is off") {
    Ppu ppu;
    setup_sprites(ppu);
    ppu.write(0xFF40, 0x91);
    set_sprite(ppu, 0, 16, 8, 0x01, 0x00);
    draw_until(ppu, 0);
    CHECK(ppu.frame()[1] == lightest);
}

TEST_CASE("PPU sprites: 8x16 uses an even tile on top and the next one below") {
    Ppu ppu;
    setup_sprites(ppu);
    ppu.write(0xFF40, 0x97);      // 0x93 + bit 2: 8x16 sprites
    ppu.write_vram(0x8040, 0xFF); // tile 4, row 0: all color 1
    ppu.write_vram(0x8041, 0x00);
    ppu.write_vram(0x8050, 0x00); // tile 5, row 0: all color 2
    ppu.write_vram(0x8051, 0xFF);
    set_sprite(ppu, 0, 16, 8, 0x05, 0x00); // odd number: the hardware uses 4 and 5
    draw_until(ppu, 8);
    CHECK(ppu.frame()[0] == light);      // line 0: tile 4, row 0
    CHECK(ppu.frame()[8 * 160] == dark); // line 8: tile 5, row 0
}

TEST_CASE("PPU sprites: partly above the screen when Y is below 16") {
    Ppu ppu;
    setup_sprites(ppu);
    ppu.write_vram(0x803C, 0xFF); // tile 3, row 6: all color 1
    ppu.write_vram(0x803D, 0x00);
    set_sprite(ppu, 0, 10, 8, 0x03, 0x00); // top at line -6
    draw_until(ppu, 0);
    CHECK(ppu.frame()[3] == light); // line 0 shows the tile's row 6
}

// --- LYC and STAT ------------------------------------------------------------

TEST_CASE("PPU: STAT bit 2 tells whether LY equals LYC") {
    Ppu ppu;
    ppu.write(0xFF45, 3);
    CHECK((ppu.read(0xFF41) & 0x04) == 0);
    ppu.tick(456 * 3);
    CHECK((ppu.read(0xFF41) & 0x04) != 0); // LY = 3 = LYC
    ppu.tick(456);
    CHECK((ppu.read(0xFF41) & 0x04) == 0);
}

TEST_CASE("PPU: only STAT bits 3 to 6 can be written, bit 7 always reads 1") {
    Ppu ppu;
    ppu.write(0xFF45, 99); // LY (0) is not LYC
    ppu.write(0xFF41, 0xFF);
    CHECK(ppu.read(0xFF41) == 0xF8);
    ppu.write(0xFF41, 0x00);
    CHECK(ppu.read(0xFF41) == 0x80);
}

TEST_CASE("PPU: the STAT interrupt rings when LY reaches LYC, only if STAT bit 6 is set") {
    Ppu ppu;
    ppu.write(0xFF45, 20);
    CHECK((ppu.tick(456 * 20) & 0x02) == 0); // bit 6 off: no ring at line 20
    ppu.write(0xFF41, 0x40);
    CHECK((ppu.tick(456 * 153) & 0x02) == 0); // lines 21-153 and 0-19: no ring
    CHECK((ppu.tick(456) & 0x02) != 0);       // line 20: ring
    ppu.write(0xFF45, 0);
    CHECK((ppu.tick(456 * 133) & 0x02) == 0); // lines 21-153: no ring
    CHECK((ppu.tick(456) & 0x02) != 0);       // back to line 0: ring
}

TEST_CASE("PPU: VBlank and STAT can ring in the same tick") {
    Ppu ppu;
    ppu.write(0xFF45, 144);
    ppu.write(0xFF41, 0x40);
    CHECK(ppu.tick(456 * 144) == 0x03); // line 144: VBlank (bit 0) and LY = LYC (bit 1)
}
