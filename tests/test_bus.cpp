#include <doctest/doctest.h>
#include "bus.h"
#include "test_helpers.h"

#include <filesystem>

// Most tests use an unloaded cartridge: it reads 0xFF everywhere,
// which is enough to test the RAM areas without a ROM file.

TEST_CASE("Bus: ROM reads 0000-7FFF go to the cartridge") {
    std::string path = write_temp_file("emu-gb-test-bus-rom.gb", make_numbered_rom());
    Cartridge cart;
    REQUIRE(cart.load(path));
    Bus bus(cart);
    CHECK(bus.read(0x0000) == 0x00);
    CHECK(bus.read(0x0134) == 0x34);
    CHECK(bus.read(0x7FFF) == 0xFF);
    std::filesystem::remove(path);
}

TEST_CASE("Bus: writes to the ROM area do not change the ROM") {
    Cartridge cart;
    Bus bus(cart);
    bus.write(0x0000, 0x12);
    bus.write(0x2000, 0x34); // games write here to switch ROM banks (MBC, step 6)
    bus.write(0x7FFF, 0x56);
    CHECK(bus.read(0x0000) == 0xFF);
    CHECK(bus.read(0x2000) == 0xFF);
    CHECK(bus.read(0x7FFF) == 0xFF);
}

TEST_CASE("Bus: RAM areas start at zero") {
    Cartridge cart;
    Bus bus(cart);
    CHECK(bus.read(0x8000) == 0x00); // VRAM
    CHECK(bus.read(0xC000) == 0x00); // WRAM
    CHECK(bus.read(0xFE00) == 0x00); // OAM
    CHECK(bus.read(0xFF01) == 0x00); // I/O
    CHECK(bus.read(0xFF80) == 0x00); // HRAM
    CHECK(bus.read(0xFFFF) == 0x00); // IE
}

TEST_CASE("Bus: WRAM C000-DFFF keeps what is written") {
    Cartridge cart;
    Bus bus(cart);
    bus.write(0xC000, 0x42);
    bus.write(0xD123, 0x99);
    bus.write(0xDFFF, 0x07);
    CHECK(bus.read(0xC000) == 0x42);
    CHECK(bus.read(0xD123) == 0x99);
    CHECK(bus.read(0xDFFF) == 0x07);
}

TEST_CASE("Bus: echo RAM E000-FDFF mirrors C000-DDFF") {
    Cartridge cart;
    Bus bus(cart);

    SUBCASE("a write to WRAM shows in the echo") {
        bus.write(0xC005, 0x42);
        bus.write(0xDDFF, 0x77);
        CHECK(bus.read(0xE005) == 0x42);
        CHECK(bus.read(0xFDFF) == 0x77);
    }
    SUBCASE("a write to the echo shows in WRAM") {
        bus.write(0xE010, 0x55);
        bus.write(0xFDFF, 0x66);
        CHECK(bus.read(0xC010) == 0x55);
        CHECK(bus.read(0xDDFF) == 0x66);
    }
}

TEST_CASE("Bus: VRAM 8000-9FFF keeps what is written") {
    Cartridge cart;
    Bus bus(cart);
    bus.write(0x8000, 0x3C);
    bus.write(0x9FFF, 0x7E);
    CHECK(bus.read(0x8000) == 0x3C);
    CHECK(bus.read(0x9FFF) == 0x7E);
}

TEST_CASE("Bus: OAM FE00-FE9F keeps what is written") {
    Cartridge cart;
    Bus bus(cart);
    bus.write(0xFE00, 0x50); // Y of sprite 0
    bus.write(0xFE9F, 0x20); // options of sprite 39
    CHECK(bus.read(0xFE00) == 0x50);
    CHECK(bus.read(0xFE9F) == 0x20);
}

TEST_CASE("Bus: FEA0-FEFF is unusable") {
    Cartridge cart;
    Bus bus(cart);
    bus.write(0xFEA0, 0x11);
    bus.write(0xFEFF, 0x22);
    CHECK(bus.read(0xFEA0) == 0xFF);
    CHECK(bus.read(0xFEFF) == 0xFF);
}

TEST_CASE("Bus: I/O registers FF00-FF7F keep what is written") {
    Cartridge cart;
    Bus bus(cart);
    bus.write(0xFF01, 0x30); // serial data
    bus.write(0xFF02, 0x81); // serial control: Blargg prints its results this way
    bus.write(0xFF46, 0xC3); // OAM DMA: Pokemon Red writes C3 here
    bus.write(0xFF7F, 0x99);
    CHECK(bus.read(0xFF01) == 0x30);
    CHECK(bus.read(0xFF02) == 0x81);
    CHECK(bus.read(0xFF46) == 0xC3);
    CHECK(bus.read(0xFF7F) == 0x99);
}

TEST_CASE("Bus: LY (FF44) comes from the PPU, which rings VBlank through IF") {
    Cartridge cart;
    Bus bus(cart);
    CHECK(bus.read(0xFF44) == 0);
    bus.tick(456);
    CHECK(bus.read(0xFF44) == 1);
    bus.write(0xFF44, 0x12); // LY is read-only: the game cannot change it
    CHECK(bus.read(0xFF44) == 1);
    CHECK(bus.read(0xFF43) == 0x00); // its neighbours are plain I/O storage
    CHECK(bus.read(0xFF45) == 0x00);
    CHECK((bus.read(0xFF0F) & 0x01) == 0);
    bus.tick(456 * 143); // up to line 144
    CHECK(bus.read(0xFF44) == 144);
    CHECK((bus.read(0xFF0F) & 0x01) != 0); // the VBlank interrupt is requested
}

TEST_CASE("Bus: the screen registers LCDC, SCY, SCX and BGP live in the PPU") {
    Cartridge cart;
    Bus bus(cart);
    CHECK(bus.read(0xFF40) == 0x91); // values left by the boot ROM
    CHECK(bus.read(0xFF42) == 0x00);
    CHECK(bus.read(0xFF43) == 0x00);
    CHECK(bus.read(0xFF47) == 0xFC);
    bus.write(0xFF40, 0x81);
    bus.write(0xFF42, 0x12);
    bus.write(0xFF43, 0x34);
    bus.write(0xFF47, 0xE4); // the palette Pokemon Red writes at 3DDC
    CHECK(bus.read(0xFF40) == 0x81);
    CHECK(bus.read(0xFF42) == 0x12);
    CHECK(bus.read(0xFF43) == 0x34);
    CHECK(bus.read(0xFF47) == 0xE4);
    CHECK(bus.read(0xFF4A) == 0x00); // WY and WX: the window's position
    CHECK(bus.read(0xFF4B) == 0x00);
    bus.write(0xFF4A, 0x90);
    bus.write(0xFF4B, 0x07);
    CHECK(bus.read(0xFF4A) == 0x90);
    CHECK(bus.read(0xFF4B) == 0x07);
    bus.write(0xFF48, 0xD2); // OBP0 and OBP1: the sprite palettes
    bus.write(0xFF49, 0x1E);
    CHECK(bus.read(0xFF48) == 0xD2);
    CHECK(bus.read(0xFF49) == 0x1E);
    CHECK(bus.read(0xFF47) == 0xE4); // BGP untouched by the sprite palettes
    CHECK(bus.read(0xFF4A) == 0x90);
    CHECK(bus.read(0xFF46) == 0x00);
}

TEST_CASE("Bus: in Gameboy Doctor mode, LY always reads 0x90") {
    // Gameboy Doctor's reference logs were recorded with LY stuck at 0x90
    Cartridge cart;
    Bus bus(cart);
    bus.enable_doctor_mode();
    CHECK(bus.read(0xFF44) == 0x90);
    bus.tick(456 * 10);
    CHECK(bus.read(0xFF44) == 0x90);       // the PPU moved, but LY does not show it
    CHECK((bus.read(0xFF0F) & 0x01) == 0); // and VBlank still rings at the real line 144
    bus.tick(456 * 134);
    CHECK((bus.read(0xFF0F) & 0x01) != 0);
}

TEST_CASE("Bus: HRAM FF80-FFFE keeps what is written") {
    Cartridge cart;
    Bus bus(cart);
    bus.write(0xFF80, 0x12);
    bus.write(0xFFFE, 0x34);
    CHECK(bus.read(0xFF80) == 0x12);
    CHECK(bus.read(0xFFFE) == 0x34);
}

TEST_CASE("Bus: IE register FFFF keeps what is written") {
    Cartridge cart;
    Bus bus(cart);
    bus.write(0xFFFF, 0x0D); // Pokemon Red enables VBlank, Timer and Serial
    CHECK(bus.read(0xFFFF) == 0x0D);
}

TEST_CASE("Bus: neighbouring areas do not overlap") {
    Cartridge cart;
    Bus bus(cart);
    bus.write(0xDFFF, 0xCC);         // last WRAM byte
    bus.write(0xFF7F, 0xAA);         // last I/O register
    bus.write(0xFFFE, 0xBB);         // last HRAM byte
    CHECK(bus.read(0xDFFF) == 0xCC); // still intact after the other writes
    CHECK(bus.read(0xFF7F) == 0xAA);
    CHECK(bus.read(0xFF80) == 0x00); // first HRAM byte
    CHECK(bus.read(0xFFFF) == 0x00); // IE
    CHECK(bus.read(0xFE00) == 0x00); // first OAM byte (not the end of the echo)
}

TEST_CASE("Bus: cartridge RAM A000-BFFF is not wired yet") {
    // Comes with the MBC at step 6. Until then it reads 0xFF.
    Cartridge cart;
    Bus bus(cart);
    bus.write(0xA000, 0x12);
    CHECK(bus.read(0xA000) == 0xFF);
    CHECK(bus.read(0xBFFF) == 0xFF);
}

TEST_CASE("Bus: FF04-FF07 reach the timer, which rings through IF") {
    Cartridge cart;
    Bus bus(cart);
    bus.write(0xFF06, 0x80); // TMA
    bus.write(0xFF05, 0xFF); // TIMA, one step before the overflow
    bus.write(0xFF07, 0x05); // on, 16 cycles
    CHECK(bus.read(0xFF07) == 0x05);
    CHECK((bus.read(0xFF0F) & 0x04) == 0);
    bus.tick(16);
    CHECK(bus.read(0xFF05) == 0x80);       // restarted from TMA
    CHECK((bus.read(0xFF0F) & 0x04) != 0); // the timer interrupt is requested
    bus.tick(0x200);
    CHECK(bus.read(0xFF04) == 0x02); // DIV moved with the same cycles
    bus.write(0xFF04, 0x55);
    CHECK(bus.read(0xFF04) == 0x00);
}

TEST_CASE("Bus: writing XX to FF46 copies XX00-XX9F into the OAM (DMA)") {
    Cartridge cart;
    Bus bus(cart);
    for (int i = 0; i < 0xA0; i++) {
        bus.write(static_cast<uint16_t>(0xC300 + i),
                  static_cast<uint8_t>(i + 1)); // like Pokemon Red's sprites at C300
    }
    bus.write(0xFF46, 0xC3);
    CHECK(bus.read(0xFE00) == 0x01); // first byte: sprite 0's Y
    CHECK(bus.read(0xFE50) == 0x51);
    CHECK(bus.read(0xFE9F) == 0xA0); // the very last byte: sprite 39's options
}

TEST_CASE("Bus: FF00 goes to the joypad, and main.cpp gives it the keyboard") {
    Cartridge cart;
    Bus bus(cart);
    CHECK(bus.read(0xFF00) == 0xFF); // nothing selected, nothing pressed
    bus.set_buttons(0x02, 0x08);     // left; Start
    bus.write(0xFF00, 0x20);         // the game picks the arrows
    CHECK(bus.read(0xFF00) == 0xED); // bit 1 (left) is 0
    bus.write(0xFF00, 0x10);         // then the action buttons
    CHECK(bus.read(0xFF00) == 0xD7); // bit 3 (Start) is 0
}

TEST_CASE("Bus: the PPU's STAT interrupt (LY = LYC) sets IF bit 1") {
    Cartridge cart;
    Bus bus(cart);
    bus.write(0xFF45, 10);   // LYC: ring at line 10
    bus.write(0xFF41, 0x40); // STAT bit 6: the LY = LYC interrupt is on
    bus.tick(456 * 9);
    CHECK((bus.read(0xFF0F) & 0x02) == 0);
    bus.tick(456); // LY becomes 10
    CHECK((bus.read(0xFF0F) & 0x02) != 0);
    CHECK(bus.read(0xFF41) == 0xC4); // bit 7 always 1, bit 6 as written, bit 2: LY = LYC
}
