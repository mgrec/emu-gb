#include "ppu.h"

bool Ppu::tick(int cycles) {
    bool vblank = false;
    line_cycles = line_cycles + cycles;
    while (line_cycles >= 456) {
        line_cycles = line_cycles - 456;
        line++;
        if (line == 144) {
            vblank = true;
        }
        if (line == 154) {
            line = 0;
        }
    }
    return vblank;
}

uint8_t Ppu::ly() const { return line; }
