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
        return vram[address - 0x8000];
    }

    if (address >= 0xFE00 && address <= 0xFE9F) {
        return oam[address - 0xFE00];
    }

    if (address == 0xFF44) {
        return 0x90;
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
        vram[address - 0x8000] = value;
    }

    if (address >= 0xFE00 && address <= 0xFE9F) {
        oam[address - 0xFE00] = value;
    }

    if (address >= 0xFF00 && address <= 0xFF7F) {
        io[address - 0xFF00] = value;
    }

    if (address == 0xFF02 && value == 0x81) {
        std::cout << static_cast<char>(io[0x01]);
    }
}
