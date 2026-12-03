#include <iostream> // std::cout, std::cerr
#include <cstdint>  // uint8_t
#include <string>   // std::string
#include <format>   // std::format
#include "cartridge.h"
#include "cpu.h"
#include <fstream>
#include <SDL3/SDL.h>

int main(int argc, char** argv) {
    // 1. Check that a ROM path was given on the command line
    if (argc < 2) {
        std::cerr << "Usage: emu-gb <rom>" << std::endl;
        return 1;
    }
    std::cout << "ROM : " << argv[1] << std::endl;

    // 2. Load the ROM into the cartridge (open, read, check size)
    Cartridge cart;
    // creates the object, like new Cartridge()
    if (!cart.load(argv[1])) {
        // load() already printed the reason
        return 1;
    }
    std::cout << "ROM size: " << cart.size() << " bytes\n";

    // 3. Title: ASCII bytes at 0x0134-0x0143, padded with 0x00 (stop at the first one)
    std::string title;
    for (uint16_t i = 0x0134; i <= 0x0143; i++) {
        if (cart.read(i) == 0) {
            break;
        }
        title += static_cast<char>(cart.read(i));
    }
    std::cout << "Title: " << title << std::endl;

    // 4. Cartridge type at 0x0147: which memory controller (MBC) the cartridge uses
    uint8_t type = cart.read(0x0147);
    std::string name;
    switch (type) {
        case 0x00:
            name = "ROM ONLY";
            break;
        case 0x01:
            name = "MBC1";
            break;
        case 0x03:
            name = "MBC1+RAM+BATTERY";
            break;
        case 0x11:
            name = "MBC3";
            break;
        case 0x13:
            name = "MBC3+RAM+BATTERY";
            break;
        case 0x19:
            name = "MBC5";
            break;
        case 0x1B:
            name = "MBC5+RAM+BATTERY";
            break;
        default:
            name = "Unknown";
    }
    std::cout << std::format("Type: {:02X} ({})\n", type, name);

    uint32_t expected = 32768u << cart.read(0x0148);
    std::cout << "Header ROM size: " << expected
              << (expected == cart.size() ? " (OK)" : " (MISMATCH)") << std::endl;

    uint8_t x = 0;
    for (uint16_t i = 0x0134; i <= 0x014C; i++) {
        x = static_cast<uint8_t>(x - cart.read(i) - 1);
    }
    std::cout << std::format("Header checksum: {:02X} ({})\n", x,
                             x == cart.read(0x014D) ? "OK" : "MISMATCH");

    // 5. Build the Game Boy: the bus, the CPU, and the optional Gameboy Doctor log
    Bus bus(cart);
    Cpu cpu(bus);

    std::ofstream log_file;
    if (argc >= 3) {
        log_file.open(argv[2]);
        bus.enable_doctor_mode(); // the reference logs expect LY to stay at 0x90
    }

    // 6. Open a window and run the Game Boy: one image per turn, about 60 per second
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return 1;
    }
    SDL_Window* window = SDL_CreateWindow("emu-gb", 160 * 4, 144 * 4, 0); // 4x the real screen
    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);         // the projector
    SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                             SDL_TEXTUREACCESS_STREAMING, 160, 144); // the film
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST); // keep pixels sharp when enlarged
    const uint64_t frame_ns = 16742706;     // one image: 70224 cycles / 4194304 Hz = 16.74 ms
    uint64_t next_frame = SDL_GetTicksNS(); // when the next image is due, in nanoseconds
    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) { // read every message the system sent us
            if (event.type == SDL_EVENT_QUIT) {
                running = false; // the window's close button was clicked
            }
        }
        const bool* keys = SDL_GetKeyboardState(nullptr);
        uint8_t directions = 0;
        uint8_t actions = 0;
        if (keys[SDL_SCANCODE_RIGHT]) {
            directions = directions | 0x01;
        }
        if (keys[SDL_SCANCODE_LEFT]) {
            directions = directions | 0x02;
        }
        if (keys[SDL_SCANCODE_UP]) {
            directions = directions | 0x04;
        }
        if (keys[SDL_SCANCODE_DOWN]) {
            directions = directions | 0x08;
        }
        if (keys[SDL_SCANCODE_X]) {
            actions = actions | 0x01;
        }
        if (keys[SDL_SCANCODE_Z]) {
            actions = actions | 0x02;
        }
        if (keys[SDL_SCANCODE_BACKSPACE]) {
            actions = actions | 0x04;
        }
        if (keys[SDL_SCANCODE_RETURN]) {
            actions = actions | 0x08;
        }
        bus.set_buttons(directions, actions);
        int frame_cycles = 0;
        while (frame_cycles < 70224) {
            if (log_file.is_open()) {
                log_file << cpu.state() << '\n';
            }
            uint16_t pc_before = cpu.program_counter();
            int cycles = cpu.step();
            if (cycles == 0) {
                running = false;
                break;
            }
            bus.tick(cycles);
            frame_cycles = frame_cycles + cycles;
            // Gameboy Doctor log: test ROMs end by jumping onto themselves forever.
            // Stop there, or the log would keep growing until the window is closed.
            if (log_file.is_open() && !cpu.is_halted() && cpu.program_counter() == pc_before) {
                std::cout << std::format("Infinite loop at {:04X}: the test has ended\n",
                                         pc_before);
                running = false;
                break;
            }
        }
        SDL_UpdateTexture(texture, nullptr, bus.frame(),
                          160 * 4);                             // copy our pixels onto the film
        SDL_RenderClear(renderer);                              // wipe the screen
        SDL_RenderTexture(renderer, texture, nullptr, nullptr); // project the film, enlarged
        SDL_RenderPresent(renderer);                            // show the result
        next_frame += frame_ns; // wait only what is left until the next image is due
        uint64_t now = SDL_GetTicksNS();
        if (now < next_frame) {
            SDL_DelayNS(next_frame - now);
        }
    }
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
