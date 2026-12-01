#include <doctest/doctest.h>
#include "timer.h"

TEST_CASE("Timer: DIV starts at 0") {
    Timer timer;
    CHECK(timer.div() == 0x00);
}

TEST_CASE("Timer: DIV goes up by one every 256 cycles") {
    Timer timer;
    timer.tick(255);
    CHECK(timer.div() == 0x00); // not yet
    timer.tick(1);
    CHECK(timer.div() == 0x01); // 256 cycles
    for (int i = 0; i < 64; i++) {
        timer.tick(4); // 64 instructions of 4 cycles = 256 more cycles
    }
    CHECK(timer.div() == 0x02);
}

TEST_CASE("Timer: DIV goes back to 0 after FF") {
    Timer timer;
    for (int i = 0; i < 255; i++) {
        timer.tick(256);
    }
    CHECK(timer.div() == 0xFF);
    timer.tick(256);
    CHECK(timer.div() == 0x00);
}

TEST_CASE("Timer: a write to DIV sets it back to 0") {
    Timer timer;
    timer.tick(0x1234);
    CHECK(timer.div() == 0x12);
    timer.reset_div();
    CHECK(timer.div() == 0x00);
    timer.tick(255);
    CHECK(timer.div() == 0x00); // the whole counter restarted, not only DIV
}

TEST_CASE("Timer: the registers are read and written through FF04 to FF07") {
    Timer timer;
    timer.write(0xFF05, 0x12);
    timer.write(0xFF06, 0x34);
    timer.write(0xFF07, 0x05);
    CHECK(timer.read(0xFF05) == 0x12);
    CHECK(timer.read(0xFF06) == 0x34);
    CHECK(timer.read(0xFF07) == 0x05);
    timer.tick(0x300);
    timer.write(0xFF04, 0x99); // any write to DIV sets it back to 0
    CHECK(timer.read(0xFF04) == 0x00);
}

TEST_CASE("Timer: TIMA does not move while the timer is off") {
    Timer timer;
    timer.write(0xFF07, 0x01); // speed 16 cycles, but bit 2 is off
    CHECK_FALSE(timer.tick(1000));
    CHECK(timer.read(0xFF05) == 0x00);
}

TEST_CASE("Timer: TIMA moves at the speed chosen in TAC") {
    const int periods[4] = {1024, 16, 64, 256};
    for (int speed = 0; speed < 4; speed++) {
        CAPTURE(speed);
        Timer timer;
        timer.write(0xFF07, static_cast<uint8_t>(0x04 | speed)); // on, at this speed
        timer.tick(periods[speed] - 1);
        CHECK(timer.read(0xFF05) == 0x00); // one cycle short
        timer.tick(1);
        CHECK(timer.read(0xFF05) == 0x01);
        timer.tick(periods[speed] * 3);
        CHECK(timer.read(0xFF05) == 0x04); // several steps in one tick
    }
}

TEST_CASE("Timer: TIMA restarts from TMA and rings when it overflows") {
    Timer timer;
    timer.write(0xFF06, 0xF0);   // TMA
    timer.write(0xFF05, 0xFE);   // TIMA
    timer.write(0xFF07, 0x05);   // on, 16 cycles
    CHECK_FALSE(timer.tick(16)); // FE -> FF
    CHECK(timer.read(0xFF05) == 0xFF);
    CHECK(timer.tick(16)); // FF -> overflow: it rings
    CHECK(timer.read(0xFF05) == 0xF0);
    CHECK_FALSE(timer.tick(16)); // F0 -> F1, no ring
    CHECK(timer.read(0xFF05) == 0xF1);
}
