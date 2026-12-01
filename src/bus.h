#pragma once
#include "cartridge.h"
#include <array>
#include <cstdint>

class Bus {
    public:
        Bus(Cartridge& cartridge);
        uint8_t read(uint16_t address) const;
        void write(uint16_t address, uint8_t value);

    private:
        Cartridge& cartridge;
        std::array<uint8_t, 0x2000> wram{};
        std::array<uint8_t, 0x7F> hram{};
        uint8_t ie = 0;
};