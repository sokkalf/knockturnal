###############################################################################
#  ATtiny85 · make-driven “Arduino” build (ATTinyCore + TinyWireS)
#  --------------------------------------------------------------------------
#  make            → build build/firmware.hex
#  make flash      → upload  (override PROGRAMMER / PORT / BAUD as you like)
#  make clean      → wipe the build/ directory
###############################################################################

### 1 · MCU / clock ###########################################################
MCU         ?= attiny85
F_CPU       ?= 8000000UL          # must match your fuses

### 2 · Paths #################################################################
# ATTinyCore checkout
AVR_CORE_PATH ?= $(HOME)/avr/cores/ATTinyCore
CORE_DIR      := $(AVR_CORE_PATH)/avr/cores/tiny
VARIANT_DIR   := $(AVR_CORE_PATH)/avr/variants/tinyx5

# Your local libraries
LIBS_DIR      := $(HOME)/avr/libs
TWS_DIR       := $(LIBS_DIR)/TinyWireS

### 3 · Flags #################################################################
COMMON_FLAGS := \
    -mmcu=$(MCU) -DF_CPU=$(F_CPU) \
    -I$(CORE_DIR) -I$(VARIANT_DIR) -DARDUINO_ARCH_AVR -DTIMER_TO_USE_FOR_MILLIS=0 -fcommon

CFLAGS   := -std=gnu11   $(COMMON_FLAGS) -Os -ffunction-sections -fdata-sections \
            -flto -Wl,--gc-sections

CXXFLAGS := -std=gnu++14 $(COMMON_FLAGS) -Os -ffunction-sections -fdata-sections \
            -flto -Wl,--gc-sections -fno-exceptions -fno-threadsafe-statics \
            -I$(TWS_DIR) -I$(TWS_DIR)/utility      # TinyWireS headers

LDFLAGS  := -mmcu=$(MCU)

### 4 · Sources ###############################################################
# --- application code ---
APP_SRC  := $(wildcard src/*.cpp)
APP_OBJ  := $(patsubst src/%.cpp,build/%.o,$(APP_SRC))

# --- TinyWireS (C + C++) ---
TWS_SRC  := $(wildcard $(TWS_DIR)/*.cpp) $(wildcard $(TWS_DIR)/utility/*.c)
TWS_OBJ  := $(patsubst $(TWS_DIR)/%.cpp,build/lib/%.o,$(filter %.cpp,$(TWS_SRC))) \
            $(patsubst $(TWS_DIR)/%.c,  build/lib/%.o,$(filter %.c,$(TWS_SRC)))

# --- ATTinyCore ---
CORE_C_SRC   := $(wildcard $(CORE_DIR)/*.c)
CORE_CPP_SRC := $(wildcard $(CORE_DIR)/*.cpp)
CORE_C_OBJ   := $(patsubst $(CORE_DIR)/%.c,  build/core/%.o,$(CORE_C_SRC))
CORE_CPP_OBJ := $(patsubst $(CORE_DIR)/%.cpp,build/core/%.o,$(CORE_CPP_SRC))
CORE_LIB     := $(CORE_DIR)/libcore.a

OBJ   := $(APP_OBJ) $(TWS_OBJ)

### 5 · Default target ########################################################
.DEFAULT_GOAL := all
all: build/firmware.hex

### 6 · Pattern rules #########################################################
# ensure an output folder exists for every object

build/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	avr-g++ $(CXXFLAGS) -c $< -o $@

# 6-B  TinyWireS (.cpp)
build/lib/%.o: $(TWS_DIR)/%.cpp
	@mkdir -p $(dir $@)
	avr-g++ $(CXXFLAGS) -c $< -o $@

# 6-C  TinyWireS (.c)
build/lib/%.o: $(TWS_DIR)/%.c
	@mkdir -p $(dir $@)
	avr-gcc $(CFLAGS) -c $< -o $@

# 6-D  ATTinyCore C / C++
build/core/%.o: $(CORE_DIR)/%.c
	@mkdir -p $(dir $@)
	avr-gcc $(CFLAGS) -c $< -o $@

build/core/%.o: $(CORE_DIR)/%.cpp
	@mkdir -p $(dir $@)
	avr-g++ $(CXXFLAGS) -c $< -o $@

# Static library for the core
$(CORE_LIB): $(CORE_C_OBJ) $(CORE_CPP_OBJ)
	avr-gcc-ar rcs $@ $^

### 7 · Link, HEX, flash ######################################################
build/firmware.elf: $(OBJ) $(CORE_LIB)
	avr-gcc $(LDFLAGS) $^ -o $@

build/firmware.hex: build/firmware.elf
	avr-objcopy -O ihex -R .eeprom $< $@

# --- upload ---
PROGRAMMER ?= stk500v1   # usbasp / usbtiny / ...
PORT       ?= /dev/ttyACM0
BAUD       ?= 19200
BITCLOCK   ?= 10

flash: build/firmware.hex
	avrdude -p $(MCU) -c $(PROGRAMMER) -P $(PORT) -b $(BAUD) -B $(BITCLOCK) \
	        -U flash:w:$<

### 8 · Clean #################################################################
clean:
	rm -rf build

.PHONY: all flash clean

