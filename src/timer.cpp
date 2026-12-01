#include "timer.h"

bool Timer::tick(int cycles) {
    counter = static_cast<uint16_t>(counter + cycles); // DIV, as before
    if ((tac & 0x04) == 0) {
        return false; // the timer is off: it cannot ring
    }
    int period = 0; // how many cycles between two TIMA steps
    switch (tac & 0x03) {
        case 0:
            period = 1024;
            break;
        case 1:
            period = 16;
            break;
        case 2:
            period = 64;
            break;
        default:
            period = 256;
            break;
    }

    bool rang = false;
    tima_cycles = tima_cycles + cycles;
    while (tima_cycles >= period) { // enough cycles for one more TIMA step
        tima_cycles = tima_cycles - period;
        if (tima == 0xFF) { // FF + 1 does not fit: overflow
            tima = tma;     // restart from TMA
            rang = true;    // and ring
        } else {
            tima++;
        }
    }
    return rang;
}

uint8_t Timer::div() const { return static_cast<uint8_t>(counter >> 8); }

void Timer::reset_div() { counter = 0; }

uint8_t Timer::read(uint16_t address) const {
    switch (address) {
        case 0xFF04:
            return div();
        case 0xFF05:
            return tima;
        case 0xFF06:
            return tma;
        default:
            return tac;
    }
}

void Timer::write(uint16_t address, uint8_t value) {
    switch (address) {
        case 0xFF04:
            reset_div();
            break;
        case 0xFF05:
            tima = value;
            break;
        case 0xFF06:
            tma = value;
            break;
        default:
            tac = value;
            break;
    }
}
