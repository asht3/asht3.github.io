# Native compilation
CC = g++
CXXFLAGS = -Wall -Wextra -Werror -g -Iinclude
LDFLAGS += -lSDL2

TARGET = chip8
NATIVE_SRCS = src/chip8.cpp src/main.cpp src/cpu.cpp src/display.cpp src/input.cpp src/memory.cpp src/sound.cpp
NATIVE_OBJS = $(patsubst src/%.cpp, obj/%.o, $(NATIVE_SRCS))
TEST_TARGET = obj/chip8_tests
TEST_SRCS = tests/test_chip8.cpp src/cpu.cpp src/display.cpp src/input.cpp src/memory.cpp
TEST_HEADERS = $(wildcard include/*.hpp)
TEST_ROMS = roms/1-chip8-logo.ch8 roms/2-ibm-logo.ch8 roms/3-corax+.ch8 \
	roms/4-flags.ch8 roms/5-quirks.ch8 roms/6-keypad.ch8 roms/7-beep.ch8

$(TARGET): $(NATIVE_OBJS)
	@mkdir -p obj
	$(CC) $(CXXFLAGS) -o $(TARGET) $(NATIVE_OBJS) $(LDFLAGS)

obj/%.o: src/%.cpp
	@mkdir -p obj
	$(CC) $(CXXFLAGS) -c $< -o $@

$(TEST_TARGET): Makefile $(TEST_SRCS) $(TEST_HEADERS) $(TEST_ROMS)
	@mkdir -p obj
	$(CC) $(CXXFLAGS) -o $@ $(TEST_SRCS) $(LDFLAGS)

test: $(TEST_TARGET)
	./$(TEST_TARGET)

# WebAssembly compilation
EMCC = emcc
WASM_FLAGS = -s WASM=1 -s MODULARIZE=1 -s EXPORT_ES6=1 -s USE_SDL=2 -s ALLOW_MEMORY_GROWTH=1 -s EXCEPTION_CATCHING_ALLOWED=all -s SINGLE_FILE=1 -s EXPORT_ALL=1
WASM_EXPORTED_FUNCTIONS = ['_malloc','_free','_load_rom','_emulate_cycle','_should_draw','_get_display_buffer','_get_display_width','_get_display_height','_key_down','_key_up','_reset']
WASM_EXPORTED_RUNTIME_METHODS = ['ccall','cwrap']

WASM_TARGET = wasm/chip8.js
WASM_SRCS = src/chip8.cpp src/cpu.cpp src/display.cpp src/input.cpp src/memory.cpp src/sound.cpp src/exports.cpp
WASM_HEADERS = $(wildcard include/*.hpp)

$(WASM_TARGET): Makefile $(WASM_SRCS) $(WASM_HEADERS)
	@mkdir -p wasm
	@echo "Building WebAssembly module..."
	$(EMCC) $(WASM_SRCS) -o $(WASM_TARGET) $(WASM_FLAGS) \
		-s EXPORTED_FUNCTIONS=$(WASM_EXPORTED_FUNCTIONS) \
		-s EXPORTED_RUNTIME_METHODS=$(WASM_EXPORTED_RUNTIME_METHODS) \
		-Iinclude \
		-s ENVIRONMENT=web \
		-s SINGLE_FILE=1

# Build both native and WebAssembly
all: $(TARGET) $(WASM_TARGET)

# WebAssembly with fallback to Docker
wasm: $(WASM_TARGET)

clean:
	rm -f $(TARGET) obj/*.o

fclean: clean
	rm -f $(TARGET) wasm/*.js wasm/*.wasm wasm/*.data

re: fclean all

run: $(TARGET)
	./$(TARGET)

# Run WebAssembly build
run-wasm: wasm
	@echo "WebAssembly files built in wasm/ directory"
	@echo "Serve with: python3 -m http.server 8000"
	@echo "Then open: http://localhost:8000"


.PHONY: clean fclean re run wasm run-wasm all test