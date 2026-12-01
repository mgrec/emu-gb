#pragma once
#include <cstdint>

class Timer {
public:
    bool tick(int cycles);
    uint8_t div() const;
    void reset_div();
    uint8_t read(uint16_t address) const;        // FF04 to FF07
    void write(uint16_t address, uint8_t value); // FF04 to FF07

private:
    uint16_t counter = 0;
    uint8_t tima = 0;    // FF05: the counter
    uint8_t tma = 0;     // FF06: the value TIMA restarts from
    uint8_t tac = 0;     // FF07: bit 2 = on/off, bits 0-1 = speed
    int tima_cycles = 0; // cycles gathered towards the next TIMA step
};
