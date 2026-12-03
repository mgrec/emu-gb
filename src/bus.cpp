#include "bus.h"
#include <iostream>

Bus::Bus(Cartridge& cartridge) : cartridge(cartridge) {}

uint8_t Bus::read(uint16_t address) const {
    if (address <= 0x7FFF) {
        return cartridge.read(address);
    }

    if (address >= 0xC000 && address <= 0xDFFF) {
        return wram[address - 0xC000];
    }

    if (address >= 0xE000 && address <= 0xFDFF) {
        return wram[address - 0xE000];
    }

    if (address >= 0xFF80 && address <= 0xFFFE) {
        return hram[address - 0xFF80];
    }

    if (address == 0xFFFF) {
        return ie;
    }

    if (address >= 0x8000 && address <= 0x9FFF) {
        return ppu.read_vram(address);
    }

    if (address >= 0xFE00 && address <= 0xFE9F) {
        return ppu.read_oam(address);
    }

    if (address == 0xFF44) {
        if (doctor_mode) {
            return 0x90; // the line Gameboy Doctor's reference logs were recorded with
        }
        return ppu.ly();
    }

    if (address >= 0xFF04 && address <= 0xFF07) {
        return timer.read(address); // DIV, TIMA, TMA and TAC live in the timer
    }

    if (address == 0xFF00) {
        return joypad.read();
    }

    if (address == 0xFF40 || address == 0xFF42 || address == 0xFF43 || address == 0xFF47 ||
        address == 0xFF4A || address == 0xFF4B || address == 0xFF48 || address == 0xFF49 ||
        address == 0xFF41 || address == 0xFF45) {
        return ppu.read(address);
    }

    if (address >= 0xFF00 && address <= 0xFF7F) {
        return io[address - 0xFF00];
    }

    return 0xFF;
}

void Bus::write(uint16_t address, uint8_t value) {
    if (address >= 0xC000 && address <= 0xDFFF) {
        wram[address - 0xC000] = value;
    }

    if (address >= 0xE000 && address <= 0xFDFF) {
        wram[address - 0xE000] = value;
    }

    if (address >= 0xFF80 && address <= 0xFFFE) {
        hram[address - 0xFF80] = value;
    }

    if (address == 0xFFFF) {
        ie = value;
    }

    if (address >= 0x8000 && address <= 0x9FFF) {
        ppu.write_vram(address, value);
    }

    if (address >= 0xFE00 && address <= 0xFE9F) {
        ppu.write_oam(address, value);
    }

    if (address == 0xFF00) {
        joypad.write(value);
    }

    if (address >= 0xFF04 && address <= 0xFF07) {
        timer.write(address, value); // DIV, TIMA, TMA and TAC live in the timer
    }

    if (address == 0xFF40 || address == 0xFF42 || address == 0xFF43 || address == 0xFF47 ||
        address == 0xFF4A || address == 0xFF4B || address == 0xFF48 || address == 0xFF49 ||
        address == 0xFF41 || address == 0xFF45) {
        ppu.write(address, value);
    }

    if (address == 0xFF46) {
        uint16_t source = value << 8;
        for (int i = 0; i <= 159; i++) {
            uint8_t val_source = read(source + i);
            ppu.write_oam(0xFE00 + i, val_source);
        }
    }

    if (address >= 0xFF00 && address <= 0xFF7F) {
        io[address - 0xFF00] = value;
    }

    if (address == 0xFF02 && value == 0x81) {
        std::cout << static_cast<char>(io[0x01]);
    }
}

void Bus::tick(int cycles) {
    if (timer.tick(cycles)) {
        io[0x0F] = static_cast<uint8_t>(io[0x0F] | 0x04); // the timer rang: IF bit 2
    }
    io[0x0F] = static_cast<uint8_t>(io[0x0F] | ppu.tick(cycles));
}

void Bus::enable_doctor_mode() { doctor_mode = true; }

const uint32_t* Bus::frame() const { return ppu.frame(); }

void Bus::set_buttons(uint8_t directions, uint8_t actions) {
    joypad.set_buttons(directions, actions);
}
