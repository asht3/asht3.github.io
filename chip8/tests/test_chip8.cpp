#include "cpu.hpp"
#include "display.hpp"
#include "input.hpp"
#include "memory.hpp"

#include <array>
#include <cstdint>
#include <exception>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

class TestFailure : public std::runtime_error {
public:
    explicit TestFailure(const std::string& message) : std::runtime_error(message) {}
};

void expect(bool condition, const std::string& message) {
    if (!condition) {
        throw TestFailure(message);
    }
}

template <typename Expected, typename Actual>
void expect_equal(const Expected& expected, const Actual& actual, const std::string& message) {
    if (expected != actual) {
        throw TestFailure(message + " (expected " + std::to_string(expected) +
                          ", got " + std::to_string(actual) + ")");
    }
}

template <typename Callable>
void expect_throws(Callable callable, const std::string& message) {
    try {
        callable();
    } catch (const std::exception&) {
        return;
    }
    throw TestFailure(message);
}

struct Fixture {
    CPU cpu;
    Memory memory;
    Display display;
    Input input;

    void put_opcode(uint16_t address, uint16_t opcode) {
        memory.write(address, static_cast<uint8_t>(opcode >> 8));
        memory.write(address + 1, static_cast<uint8_t>(opcode & 0xFF));
    }

    void execute(uint16_t opcode) {
        const uint16_t address = cpu.get_pc();
        put_opcode(address, opcode);
        cpu.execute_cycle(memory, display, input);
    }

    std::array<uint8_t, 16> read_registers() {
        const uint16_t saved_pc = cpu.get_pc();
        put_opcode(0x300, 0xA400);
        put_opcode(0x302, 0xFF55);
        cpu.set_pc(0x300);
        cpu.execute_cycle(memory, display, input);
        cpu.execute_cycle(memory, display, input);

        std::array<uint8_t, 16> registers{};
        for (uint16_t index = 0; index < registers.size(); ++index) {
            registers[index] = memory.read(0x400 + index);
        }
        cpu.set_pc(saved_pc);
        return registers;
    }
};

void test_add_carry_and_subtract_borrow() {
    Fixture fixture;
    fixture.cpu.set_V(1, 250);
    fixture.cpu.set_V(2, 10);
    fixture.execute(0x8124);
    auto registers = fixture.read_registers();
    expect_equal(4, registers[1], "8xy4 should keep the low byte of the sum");
    expect_equal(1, registers[0xF], "8xy4 should set VF on carry");

    fixture.cpu.reset();
    fixture.cpu.set_V(1, 4);
    fixture.cpu.set_V(2, 10);
    fixture.execute(0x8125);
    registers = fixture.read_registers();
    expect_equal(250, registers[1], "8xy5 should wrap subtraction to one byte");
    expect_equal(0, registers[0xF], "8xy5 should clear VF on borrow");
}

void test_shift_uses_vy_and_sets_flag() {
    Fixture fixture;
    fixture.cpu.set_V(2, 0x81);
    fixture.execute(0x8126);
    auto registers = fixture.read_registers();
    expect_equal(0x40, registers[1], "8xy6 should shift the configured Vy source");
    expect_equal(1, registers[0xF], "8xy6 should copy the low bit to VF");

    fixture.cpu.reset();
    fixture.cpu.set_V(2, 0x81);
    fixture.execute(0x812E);
    registers = fixture.read_registers();
    expect_equal(0x02, registers[1], "8xyE should shift the configured Vy source");
    expect_equal(1, registers[0xF], "8xyE should copy the high bit to VF");
}

void test_skip_and_control_flow_edges() {
    Fixture fixture;
    fixture.cpu.set_V(0, 0xA);
    fixture.input.set_key(0xA, true);
    fixture.execute(0xE09E);
    expect_equal(0x204, fixture.cpu.get_pc(), "SKP should skip when the selected key is down");

    fixture.cpu.set_pc(0x200);
    fixture.input.set_key(0xA, false);
    fixture.execute(0xE0A1);
    expect_equal(0x204, fixture.cpu.get_pc(), "SKNP should skip when the selected key is up");

    fixture.cpu.reset();
    fixture.put_opcode(0x200, 0x2208);
    fixture.put_opcode(0x208, 0x00EE);
    fixture.execute(0x2208);
    expect_equal(0x208, fixture.cpu.get_pc(), "CALL should jump to its target");
    fixture.execute(0x00EE);
    expect_equal(0x202, fixture.cpu.get_pc(), "RET should resume after the call");

    expect_throws([&fixture] { fixture.cpu.pop_stack(); }, "Popping an empty stack should throw");
    for (uint16_t index = 0; index < 16; ++index) {
        fixture.cpu.push_stack(index);
    }
    expect_throws([&fixture] { fixture.cpu.push_stack(16); }, "Pushing a full stack should throw");
}

void test_key_input_and_fx0a_wait_resume() {
    Fixture fixture;
    fixture.input.set_key(0x10, true);
    expect(!fixture.input.is_pressed(0x10), "An out-of-range key must not be stored");
    expect(!fixture.input.is_pressed(-1), "A negative key lookup must be released");

    fixture.execute(0xF10A);
    expect(fixture.cpu.is_waiting_for_key(), "Fx0A should report waiting when no key is down");
    expect_equal(0x200, fixture.cpu.get_pc(), "Fx0A should retry the same instruction while waiting");

    SDL_Event event{};
    event.type = SDL_KEYDOWN;
    event.key.keysym.sym = SDLK_c;
    fixture.input.handle_input_sdl(event);
    fixture.execute(0xF10A);
    expect(fixture.cpu.is_waiting_for_key(), "Fx0A should keep waiting while the accepted key is held");
    expect_equal(0x200, fixture.cpu.get_pc(), "Fx0A should remain on the instruction while the key is held");
    fixture.execute(0xF10A);
    expect_equal(0x200, fixture.cpu.get_pc(), "Repeated cycles must not finish Fx0A before key-up");

    event.type = SDL_KEYUP;
    fixture.input.handle_input_sdl(event);
    fixture.execute(0xF10A);
    expect(!fixture.cpu.is_waiting_for_key(), "Fx0A should complete after the accepted key is released");
    expect_equal(0x202, fixture.cpu.get_pc(), "Fx0A should advance after key-up");
    expect_equal(0xB, fixture.read_registers()[1], "Fx0A should store the pressed key index");

    Fixture quick_tap;
    quick_tap.execute(0xF20A);
    quick_tap.input.set_key(0x4, true);
    quick_tap.input.set_key(0x4, false);
    quick_tap.execute(0xF20A);
    expect(!quick_tap.cpu.is_waiting_for_key(), "Fx0A should capture a press and release between CPU cycles");
    expect_equal(0x202, quick_tap.cpu.get_pc(), "A quick key tap should complete Fx0A");
    expect_equal(0x4, quick_tap.read_registers()[2], "Fx0A should preserve the quick-tapped key index");

    Fixture preheld;
    preheld.input.set_key(0xB, true);
    preheld.execute(0xF30A);
    preheld.execute(0xF30A);
    expect(preheld.cpu.is_waiting_for_key(), "Fx0A should ignore a key held before entering the wait");
    preheld.input.set_key(0xB, false);
    preheld.input.set_key(0xB, true);
    preheld.execute(0xF30A);
    expect(preheld.cpu.is_waiting_for_key(), "Fx0A should wait for release after a fresh press");
    preheld.input.set_key(0xB, false);
    preheld.execute(0xF30A);
    expect(!preheld.cpu.is_waiting_for_key(), "A fresh press followed by release should complete Fx0A");
}

void test_sdl_key_down_and_key_up_events() {
    Fixture fixture;
    const std::array<std::pair<SDL_Keycode, uint8_t>, 16> keymap = {{
        {SDLK_1, 0x1}, {SDLK_2, 0x2}, {SDLK_3, 0x3}, {SDLK_4, 0xC},
        {SDLK_q, 0x4}, {SDLK_w, 0x5}, {SDLK_e, 0x6}, {SDLK_r, 0xD},
        {SDLK_a, 0x7}, {SDLK_s, 0x8}, {SDLK_d, 0x9}, {SDLK_f, 0xE},
        {SDLK_z, 0xA}, {SDLK_x, 0x0}, {SDLK_c, 0xB}, {SDLK_v, 0xF},
    }};

    for (const auto& mapping : keymap) {
        SDL_Event event{};
        event.type = SDL_KEYDOWN;
        event.key.keysym.sym = mapping.first;
        fixture.input.handle_input_sdl(event);
        expect(fixture.input.is_pressed(mapping.second), "SDL key-down should set the mapped CHIP-8 key");

        event.type = SDL_KEYUP;
        fixture.input.handle_input_sdl(event);
        expect(!fixture.input.is_pressed(mapping.second), "SDL key-up should release the mapped CHIP-8 key");
    }
}

void test_memory_bounds_and_bcd() {
    Fixture fixture;
    expect_throws([&fixture] { fixture.memory.read(4096); }, "Reading past memory should throw");
    expect_throws([&fixture] { fixture.memory.write(4096, 0); }, "Writing past memory should throw");

    fixture.cpu.set_V(3, 255);
    fixture.execute(0xA300);
    fixture.execute(0xF333);
    expect_equal(2, fixture.memory.read(0x300), "Fx33 should store the hundreds digit");
    expect_equal(5, fixture.memory.read(0x301), "Fx33 should store the tens digit");
    expect_equal(5, fixture.memory.read(0x302), "Fx33 should store the ones digit");
}

void test_register_memory_round_trip_and_timers() {
    Fixture fixture;
    fixture.cpu.set_V(0, 0x12);
    fixture.cpu.set_V(1, 0x34);
    fixture.execute(0xA300);
    fixture.execute(0xF155);
    expect_equal(0x12, fixture.memory.read(0x300), "Fx55 should store V0");
    expect_equal(0x34, fixture.memory.read(0x301), "Fx55 should store V1");

    fixture.memory.write(0x310, 0x56);
    fixture.memory.write(0x311, 0x78);
    fixture.execute(0xA310);
    fixture.execute(0xF165);
    auto registers = fixture.read_registers();
    expect_equal(0x56, registers[0], "Fx65 should load V0");
    expect_equal(0x78, registers[1], "Fx65 should load V1");

    fixture.cpu.reset();
    fixture.cpu.set_V(2, 2);
    fixture.execute(0xF215);
    fixture.cpu.update_timers();
    fixture.cpu.update_timers();
    fixture.execute(0xF307);
    expect_equal(0, fixture.read_registers()[3], "The delay timer should stop at zero");

    fixture.cpu.set_V(4, 2);
    fixture.execute(0xF418);
    expect_equal(2, fixture.cpu.get_sound_timer(), "Fx18 should set the sound timer");
    fixture.cpu.update_timers();
    expect_equal(1, fixture.cpu.get_sound_timer(), "The sound timer should decrement by one tick");
}

void test_display_collision_clipping_and_vblank_retry() {
    Fixture fixture;
    uint8_t edge_sprite[] = {0xC0};
    expect(!fixture.display.draw_sprite(63, 31, edge_sprite, 1), "First draw should not collide");
    expect(fixture.display.get_pixel(63, 31), "The first sprite pixel should draw at the right edge");
    expect(!fixture.display.get_pixel(0, 31), "Sprite pixels past the right edge should clip");
    expect(fixture.display.draw_sprite(63, 31, edge_sprite, 1), "Drawing the same sprite should collide");
    expect(!fixture.display.get_pixel(63, 31), "A colliding sprite should XOR the pixel off");

    fixture.cpu.set_V(0, 0);
    fixture.cpu.set_V(1, 0);
    fixture.execute(0xA300);
    fixture.memory.write(0x300, 0x80);
    fixture.put_opcode(0x202, 0xD011);
    fixture.execute(0xD011);
    expect_equal(0x202, fixture.cpu.get_pc(), "A draw without vblank should retry the instruction");
    expect(fixture.display.is_frame_blocked(), "A draw without vblank should block the frame");

    fixture.display.set_vblank();
    fixture.execute(0xD011);
    expect_equal(0x204, fixture.cpu.get_pc(), "A draw with vblank should advance the PC");
    expect(fixture.display.get_pixel(0, 0), "A draw with vblank should update the display");
}

void test_local_keypad_rom_key_checks() {
    Fixture fixture;
    fixture.memory.load_rom("roms/6-keypad.ch8", CPU().START_ADDRESS);

    expect_equal(0x130C, static_cast<uint16_t>(fixture.memory.read(0x200) << 8) |
                             fixture.memory.read(0x201),
                 "The keypad ROM should retain its startup jump");
    fixture.execute(0x130C);
    expect_equal(0x30C, fixture.cpu.get_pc(), "The keypad ROM startup jump should resolve correctly");

    uint16_t skp_address = 0;
    uint16_t sknp_address = 0;
    for (uint16_t address = 0x200; address < 0x200 + 913; address += 2) {
        const uint16_t opcode = static_cast<uint16_t>(fixture.memory.read(address) << 8) |
                                fixture.memory.read(address + 1);
        if ((opcode & 0xF0FF) == 0xE09E && skp_address == 0) {
            skp_address = address;
        } else if ((opcode & 0xF0FF) == 0xE0A1 && sknp_address == 0) {
            sknp_address = address;
        }
    }

    expect(skp_address != 0, "The keypad ROM should include an Ex9E check");
    expect(sknp_address != 0, "The keypad ROM should include an ExA1 check");

    fixture.cpu.set_V(0, 0);
    fixture.input.set_key(0, true);
    fixture.cpu.set_pc(skp_address);
    fixture.cpu.execute_cycle(fixture.memory, fixture.display, fixture.input);
    expect_equal(skp_address + 4, fixture.cpu.get_pc(), "The ROM's Ex9E should skip for a pressed key");

    fixture.input.set_key(0, false);
    fixture.cpu.set_pc(sknp_address);
    fixture.cpu.execute_cycle(fixture.memory, fixture.display, fixture.input);
    expect_equal(sknp_address + 4, fixture.cpu.get_pc(), "The ROM's ExA1 should skip for a released key");
}

void test_local_keypad_rom_getkey_waits_for_release() {
    Fixture fixture;
    fixture.memory.load_rom("roms/6-keypad.ch8", CPU().START_ADDRESS);
    fixture.memory.write(0x1FF, 3);

    bool saw_key_wait = false;
    bool key_is_down = false;
    bool key_was_released = false;
    bool completed_getkey = false;
    int held_cycles = 0;
    uint16_t wait_pc = 0;

    for (int cycle = 0; cycle < 4096; ++cycle) {
        if (cycle % 15 == 0) {
            fixture.display.set_vblank();
        }

        if (key_is_down && held_cycles >= 3) {
            fixture.input.set_key(0xB, false);
            key_is_down = false;
            key_was_released = true;
        }

        fixture.cpu.execute_cycle(fixture.memory, fixture.display, fixture.input);

        if (!saw_key_wait && fixture.cpu.is_waiting_for_key()) {
            saw_key_wait = true;
            wait_pc = fixture.cpu.get_pc();
            fixture.input.set_key(0xB, true);
            key_is_down = true;
        } else if (key_is_down) {
            ++held_cycles;
        }

        if (key_was_released && !fixture.cpu.is_waiting_for_key()) {
            completed_getkey = true;
            break;
        }
    }

    expect(saw_key_wait, "Forced keypad option 3 should reach Fx0A within the cycle budget");
    expect(completed_getkey, "The keypad ROM should complete Fx0A after scripted key-up");
    expect_equal(wait_pc + 2, fixture.cpu.get_pc(), "The keypad ROM should resume after the Fx0A instruction");
}

void run_for_cycles(Fixture& fixture, int cycle_budget) {
    for (int cycle = 0; cycle < cycle_budget; ++cycle) {
        if (cycle % 15 == 0) {
            fixture.display.set_vblank();
        }
        fixture.cpu.execute_cycle(fixture.memory, fixture.display, fixture.input);
        if (cycle % 15 == 14) {
            fixture.cpu.update_timers();
        }
    }
}

void test_local_timendus_display_roms_draw() {
    const std::array<const char*, 3> roms = {
        "roms/1-chip8-logo.ch8",
        "roms/2-ibm-logo.ch8",
        "roms/3-corax+.ch8",
    };

    for (const char* rom : roms) {
        Fixture fixture;
        fixture.memory.load_rom(rom, CPU().START_ADDRESS);
        run_for_cycles(fixture, 1200);

        bool any_pixel = false;
        for (uint8_t y = 0; y < 32; ++y) {
            for (uint8_t x = 0; x < 64; ++x) {
                any_pixel = any_pixel || fixture.display.get_pixel(x, y);
            }
        }
        expect(any_pixel, std::string(rom) + " should draw to the framebuffer within the cycle budget");
    }
}

void test_local_timendus_remaining_roms_execute_boundedly() {
    const std::array<const char*, 4> roms = {
        "roms/4-flags.ch8",
        "roms/5-quirks.ch8",
        "roms/6-keypad.ch8",
        "roms/7-beep.ch8",
    };

    for (const char* rom : roms) {
        Fixture fixture;
        fixture.memory.load_rom(rom, CPU().START_ADDRESS);
        run_for_cycles(fixture, 1200);
        expect(fixture.cpu.get_pc() < 4096,
               std::string(rom) + " should remain within CHIP-8 memory during bounded execution");
    }
}

using Test = std::pair<std::string, std::function<void()>>;

} // namespace

int main() {
    const std::vector<Test> tests = {
        {"add carry and subtract borrow", test_add_carry_and_subtract_borrow},
        {"shift source and flags", test_shift_uses_vy_and_sets_flag},
        {"skip and control flow", test_skip_and_control_flow_edges},
        {"key input and Fx0A", test_key_input_and_fx0a_wait_resume},
        {"SDL key-down and key-up", test_sdl_key_down_and_key_up_events},
        {"memory bounds and BCD", test_memory_bounds_and_bcd},
        {"register memory and timers", test_register_memory_round_trip_and_timers},
        {"display collision clipping and vblank", test_display_collision_clipping_and_vblank_retry},
        {"keypad ROM key checks", test_local_keypad_rom_key_checks},
        {"keypad ROM Fx0A release", test_local_keypad_rom_getkey_waits_for_release},
        {"local Timendus display ROM smoke", test_local_timendus_display_roms_draw},
        {"local Timendus remaining ROM smoke", test_local_timendus_remaining_roms_execute_boundedly},
    };

    std::size_t failures = 0;
    for (const auto& test : tests) {
        try {
            test.second();
            std::cout << "[PASS] " << test.first << '\n';
        } catch (const std::exception& error) {
            ++failures;
            std::cerr << "[FAIL] " << test.first << ": " << error.what() << '\n';
        }
    }

    std::cout << tests.size() - failures << '/' << tests.size() << " tests passed\n";
    return failures == 0 ? 0 : 1;
}