#pragma once
#include <cstdint>

class Ppu {
public:
    bool tick(int cycles);
    uint8_t ly() const;

private:
    uint8_t line = 0;
    int line_cycles = 0;
};
