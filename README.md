# emu-gb

A Game Boy / Game Boy Color emulator written in C++20.

This is a personal, non-commercial learning project. The goal is to understand how the Game Boy works by emulating it, one component at a time, with small testable steps.

## Progress

- [x] **1. Load a ROM and print its cartridge header**: title, cartridge type, ROM size and header checksum
- [x] **2. Memory bus and memory map**
  - [x] Cartridge ROM (`0000-7FFF`)
  - [x] VRAM (`8000-9FFF`)
  - [x] WRAM (`C000-DFFF`) and its echo (`E000-FDFF`)
  - [x] OAM (`FE00-FE9F`), with the unusable area `FEA0-FEFF`
  - [x] I/O registers (`FF00-FF7F`), plain storage for now
  - [x] HRAM (`FF80-FFFE`) and the IE register (`FFFF`)
  - [x] Unit tests for the bus and the cartridge
- [x] **3. CPU (SM83)**: registers, flags, opcodes, then the `CB` prefix. Validated with Blargg's `cpu_instrs` and Gameboy Doctor logs.
  - [x] `Cpu` class: registers set to their post-boot values, `fetch()`, `step()` returning the cycles, Gameboy Doctor log (LY reads `0x90` until the PPU exists)
  - [x] Loads: `LD r, r'`, `LD r, n8`, `LD rr, n16`, `LD` with `[BC]`, `[DE]`, `[HL+]`, `[HL-]`, `[a16]`
  - [x] Increments and decrements: `INC` and `DEC`, on 8 and 16 bits
  - [x] Jumps: `JP` and `JR`, with their conditions, and `JP HL`
  - [x] Interrupt switch: `DI` and `EI`
  - [x] I/O shortcuts: `LDH`
  - [x] The stack: `CALL`, `RET`, `RETI`, `PUSH`, `POP`, `RST`
  - [x] Logic: `AND`, `OR`, `XOR`
  - [x] Arithmetic: `ADD`, `ADC`, `SUB`, `SBC`, `CP`, on 8 and 16 bits
  - [x] Rotations and the rest: `RLCA`, `RRCA`, `RLA`, `RRA`, `DAA`, `CPL`, `SCF`, `CCF` (`HALT` came with the interrupts, step 4; `STOP` is still to do)
  - [x] `CB` prefix: rotations, shifts, `SWAP`, `BIT`, `RES` and `SET`
  - [x] Blargg `cpu_instrs`: tests 01 and 03 to 11 print "Passed" through the serial port and match Gameboy Doctor (02 passes since step 4, with the interrupts)

  **244 of 245** instructions written in the main table (only `STOP` is missing), and all 256 in the `CB` table.
- [x] **4. Timer and interrupts**
  - [x] The CPU answers interrupts: IE (`FFFF`), IF (`FF0F`) and the five addresses `0040` to `0060`
  - [x] `EI` takes effect after the next instruction
  - [x] `HALT`: the CPU sleeps until an enabled interrupt is requested
  - [x] `Timer` class: the DIV counter
  - [x] TIMA, TMA and TAC, and the timer interrupt
  - [x] The timer lives on the bus: after each instruction, `bus.tick(cycles)` moves it forward and an overflow sets IF bit 2
  - [x] Blargg `02-interrupts` passes: **all 11 `cpu_instrs` tests pass**
- [x] **5. PPU (graphics)**: background, window, sprites. Validated with `dmg-acid2`, then a real game.
  - [x] Open a window with SDL3
  - [x] Show a 160 × 144 image in the window (a test pattern of the 4 shades for now)
  - [x] `PPU` class: LY and the screen timing (scanlines, VBlank and its interrupt)
  - [x] Draw the background: VRAM tiles, tile map, scrolling and the BGP palette. Blargg tests now show their result on screen.
  - [x] Main loop at the screen's pace: the CPU and the screen run together, one image every 70,224 cycles, 59.7 images per second
  - [x] The window layer (WY, WX and its own line counter) and the rest of LCDC: both tile maps (`9800` / `9C00`), both tile layouts (`8000` / `8800`), background and screen on/off
  - [x] Sprites: OAM and the OAM DMA copy (`FF46`), 8×8 and 8×16 sprites, flips, OBP0/OBP1 palettes, transparency, priority behind the background, at most 10 per line
  - [x] Buttons: `Joypad` class behind `FF00` (the game picks the arrows or the action buttons, 0 = pressed), fed with the keyboard at every image
  - [x] `dmg-acid2`, then Tetris playable: with the LY=LYC interrupt (`FF45` LYC, `FF41` STAT), `dmg-acid2` matches its reference image pixel for pixel, and **Tetris is playable** (no sound yet)
- [ ] **6. Memory bank controllers** (MBC1, MBC3, MBC5) and battery saves, up to Pokémon Red/Blue
- [ ] **7. APU (sound)**
- [ ] **8. Game Boy Color**

## How it works

### The big picture

The Game Boy CPU only knows one thing: memory addresses. Everything it does is reading or writing one byte at an address from `0x0000` to `0xFFFF`. Behind those 65,536 addresses sit different chips: the cartridge, the work RAM, the video RAM, the hardware registers…

The **bus** is the switchboard between them. It looks at the address and forwards the request to the right chip, a bit like a web router sends each URL to the right controller.

```mermaid
flowchart LR
    CPU["CPU (SM83)<br/><i>step 3</i>"] -- "read(address)<br/>write(address, value)" --> BUS

    subgraph BUS["Bus: the memory map"]
        direction TB
        WRAM["WRAM<br/>C000-DFFF<br/>(echo E000-FDFF)"]
        IO["I/O registers<br/>FF00-FF7F"]
        HRAM["HRAM + IE<br/>FF80-FFFF"]
    end

    BUS -- "0000-7FFF" --> CART["Cartridge<br/>ROM"]

    BUS -- "8000-9FFF, FE00-FE9F" --> PPU["PPU + VRAM + OAM<br/><i>step 5</i>"]
    IO -.-> PPU
    IO -.-> TIMER["Timer<br/><i>step 4</i>"]
    IO -.-> JOYPAD["Joypad<br/><i>step 5</i>"]
    IO -.-> APU["APU<br/><i>step 7</i>"]

    classDef planned stroke-dasharray: 5 5
    class APU planned
```

Dashed boxes are not written yet. The RAM areas are plain byte arrays inside the bus, except the VRAM and the OAM: they live in the PPU, which reads them all the time to draw. Each component takes over its own I/O registers: `FF00` goes to the joypad; `FF04-FF07` go to the timer; `FF40` to `FF45` and `FF47` to `FF4B` (LCDC, STAT, SCY, SCX, LY, LYC, BGP, OBP0, OBP1, WY, WX) go to the PPU. Writing `XX` to `FF46` copies `XX00-XX9F` into the OAM (the DMA copy games use to update their sprites). The other registers are plain storage for now.

### Following one read

Each area is a fixed-size array. To find the right cell, the bus subtracts the start of the area from the address:

```mermaid
sequenceDiagram
    participant CPU
    participant Bus
    participant WRAM as wram array (0x2000 bytes)
    CPU->>Bus: read(0xC005)
    Note over Bus: 0xC005 is in C000-DFFF<br/>index = 0xC005 - 0xC000 = 5
    Bus->>WRAM: wram[5]
    WRAM-->>Bus: 0x42
    Bus-->>CPU: 0x42
```

The echo area `E000-FDFF` reaches the same chip, so `0xE005 - 0xE000 = 5` lands on the same cell as `0xC005`.

### Memory map

| Range | Size | Area | Used for | Status |
|---|---|---|---|---|
| `0000-7FFF` | 32 KiB | Cartridge ROM | the game's code and data | ✅ read |
| `8000-9FFF` | 8 KiB | VRAM | tiles (8×8 pixel drawings) and background maps | ✅ in the PPU |
| `A000-BFFF` | 8 KiB | Cartridge RAM | battery-backed saves | step 6 |
| `C000-DFFF` | 8 KiB | WRAM | the game's working memory | ✅ |
| `E000-FDFF` | | Echo RAM | mirror of `C000-DDFF` | ✅ |
| `FE00-FE9F` | 160 B | OAM | 40 sprites × 4 bytes (Y, X, tile, options) | ✅ in the PPU |
| `FEA0-FEFF` | | Unusable | reads `0xFF` | ✅ |
| `FF00-FF7F` | 128 B | I/O registers | joypad, serial, timer, sound, screen | ✅ joypad, timer and screen registers wired, the rest storage only |
| `FF80-FFFE` | 127 B | HRAM | small fast RAM inside the CPU | ✅ |
| `FFFF` | 1 B | IE | which interrupts are enabled | ✅ |

Size of an area = end − start + 1. For example, VRAM is `0x9FFF - 0x8000 + 1 = 0x2000` bytes (8 KiB).

### The main loop (from step 3)

```mermaid
flowchart LR
    A["CPU runs<br/>one instruction"] --> B["it returns the number<br/>of cycles it took"]
    B --> C["timer, PPU and APU<br/>advance by the same cycles"]
    C --> A
```

The CPU never talks to the other components directly: it only goes through the bus.

Since step 5, this loop runs inside the window, one image at a time: the CPU runs for 70,224 cycles (one whole image, drawn by the PPU on the way), the window shows that image, then the emulator waits until the next image is due, 16.74 ms after the previous one. That makes 59.7 images per second, like the real console. Games count their time in images, so a wrong pace would make them run in slow motion or fast forward.

### Running one instruction

Each call to `Cpu::step()` is one fetch, decode, execute turn:

1. **Fetch**: read the byte at PC through the bus, then move PC forward.
2. **Decode**: a `switch` on that byte, the opcode, with one `case` per instruction.
3. **Execute**: read the operands with more fetches, update the registers, the flags or the memory, and return the number of cycles.

The first instructions of most cartridges show the idea:

| Address | Bytes | Instruction | Effect |
|---|---|---|---|
| `0100` | `00` | `NOP` | nothing |
| `0101` | `C3 50 01` | `JP 0150` | PC = `0150` (16-bit values are little-endian: low byte first) |

### Reading the opcode table

The [opcode table](https://gbdev.io/gb-opcodes/optables/) gives everything a `case` needs. The row is the first hex digit of the opcode and the column the second, so `0x47` is row `4x`, column `x7`:

```
LD B, A      the instruction: destination first, then source
1  4         1 byte long, 4 cycles
- - - -      the flags Z N H C: a letter = computed, 0 or 1 = forced, - = unchanged
```

### The flags register

F holds four flags describing the result of the last calculation. Conditional jumps read them.

| Bit | Flag | Mask | Set when |
|---|---|---|---|
| 7 | Z | `0x80` | the result is zero |
| 6 | N | `0x40` | the instruction was a subtraction |
| 5 | H | `0x20` | there was a carry out of bit 3 (half carry) |
| 4 | C | `0x10` | there was a carry out of bit 7 |

Bits 0 to 3 are always 0. At startup F is `0xB0`: Z, H and C set.

## Project layout

```
src/
  main.cpp        entry point: loads a ROM, then runs the Game Boy in an SDL3 window, one image at a time
  cartridge.*     ROM loading (later: memory bank controllers and saves)
  bus.*           memory map: read(address) / write(address, value)
  cpu.*           SM83 CPU: registers, fetch, one case per opcode
  ppu.*           PPU: VRAM, OAM, LY, the scanline timing, the VBlank and LY=LYC interrupts, the background, the window and the sprites
  timer.*         timer: DIV, TIMA, TMA, TAC and the timer interrupt
  apu.*           planned: sound
  joypad.*        buttons: FF00, fed with the keyboard
tests/            unit tests (doctest)
```

One hardware component is one class. The core sources are built as the `emu_core` library, shared by the emulator and the tests.

## Building

Requirements: CMake 3.25+ and a C++20 compiler (Clang, GCC or MSVC). [SDL3](https://www.libsdl.org/) is used when installed (`brew install sdl3` on macOS), and downloaded and built by CMake otherwise. The [doctest](https://github.com/doctest/doctest) test framework is downloaded automatically by CMake.

```bash
cmake -S . -B build
cmake --build build
```

Debug is the default build type. On Clang and GCC it enables AddressSanitizer and UndefinedBehaviorSanitizer, which stop the program at the first out-of-bounds access.

Run the emulator on a ROM:

```bash
./build/emu-gb path/to/cpu_instrs/individual/01-special.gb
```

```
ROM : path/to/cpu_instrs/individual/01-special.gb
ROM size: 32768 bytes
Title:
Type: 01 (MBC1)
Header ROM size: 32768 (OK)
Header checksum: 66 (OK)
01-special


Passed
```

A window opens and shows the test running, at the real console's speed. Close it to quit.

Keys: the arrows for the D-pad, X for A, Z for B (W on an AZERTY keyboard), Return for Start, Backspace for Select. Blargg's tests also send their result through the serial port, the plug of the link cable: each byte written to `FF01`, then sent by writing `0x81` to `FF02`, is printed in the terminal.

Run the unit tests:

```bash
ctest --test-dir build --output-on-failure
```

## Checking the CPU with Gameboy Doctor

[Gameboy Doctor](https://github.com/robert/gameboy-doctor) compares the CPU state, instruction by instruction, with a log from a working emulator. Give the emulator a second argument to write that log, then pass it to the Doctor with the number of the Blargg test:

```bash
./build/emu-gb "path/to/cpu_instrs/individual/01-special.gb" cpu.log
python3 path/to/gameboy-doctor cpu.log cpu_instrs 1
```

The reference logs were recorded with LY (`FF44`) stuck at `0x90`. So when the log argument is given, the bus switches to "Doctor mode": LY always reads `0x90`. Without it, LY comes from the PPU.

The Doctor answers in one of two ways:

- **`Mismatch in CPU state at line N`**: an instruction gives a wrong result. It shows the differing registers and the last instruction executed.
- **`matched … lines, but then it ended`**: everything so far is right, and the emulator stopped on an instruction it does not know yet (`Unknown opcode XX`). That opcode is the next one to write.

Test ROMs end with an instruction that jumps onto itself forever. When a log is written, the emulator detects it and stops (`Infinite loop at XXXX: the test has ended`), so the log does not keep growing. Without a log, it keeps looping like the real console, and the window keeps showing the result. Some reference logs keep recording that loop for a while, so the Doctor may then say the log ended too soon even though the test reached its end.

## ROMs

No ROM or boot ROM is included in this repository. Use ROMs you own, or freely distributed test ROMs:

- [Blargg's test ROMs](https://github.com/retrio/gb-test-roms) (`cpu_instrs`…)
- [Mooneye test suite](https://github.com/Gekkio/mooneye-test-suite)
- [dmg-acid2](https://github.com/mattcurrie/dmg-acid2)
- The [game-boy-test-roms](https://github.com/c-sp/game-boy-test-roms) collection gathers most of them.

The emulator does not need a boot ROM. At startup, it sets the registers to the values the boot ROM leaves behind.

## Resources

- [Pan Docs](https://gbdev.io/pandocs/): the hardware reference
- [Opcode tables](https://gbdev.io/gb-opcodes/optables/)
- [Gameboy Doctor](https://github.com/robert/gameboy-doctor): compares CPU logs line by line

## License

[MIT](LICENSE)
