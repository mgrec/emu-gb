#include "bus.h"

Bus::Bus(Cartridge &cartridge): cartridge(cartridge) {}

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
}