#pragma once
#include "cartridge.h"
#include <array>
#include <cstdint>
#include "ppu.h"
#include "timer.h"
#include "joypad.h"

class Bus {
public:
    Bus(Cartridge& cartridge);
    uint8_t read(uint16_t address) const;
    void write(uint16_t address, uint8_t value);
    void tick(int cycles);         // time passes for the chips on the bus
    void enable_doctor_mode();     // LY always reads 0x90, like Gameboy Doctor's reference logs
    const uint32_t* frame() const; // the PPU's finished image
    void set_buttons(uint8_t directions, uint8_t actions); // the keyboard's state, 1 = pressed

private:
    bool doctor_mode = false;
    Cartridge& cartridge;
    std::array<uint8_t, 0x2000> wram{};
    std::array<uint8_t, 0x7F> hram{};
    uint8_t ie = 0;
    std::array<uint8_t, 0x80> io{};
    Timer timer;
    Ppu ppu;
    Joypad joypad;
};
