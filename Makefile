###############################################################################
#  Arduino-style build for an ATtiny85 with ATTinyCore + avr-gcc + make
#  --------------------------------------------------------------------------
#  • `make`         → build  build/firmware.hex
#  • `make flash`   → upload (PROGRAMMER=usbasp by default, override as needed)
#  • `make clean`   → wipe the build/ directory
###############################################################################

## 1.  MCU / clock ------------------------------------------------------------
MCU         ?= attiny85
F_CPU       ?= 8000000UL          # must match your fuses

## 2.  Where ATTinyCore is cloned --------------------------------------------
AVR_CORE_PATH  ?= $(HOME)/avr/cores/ATTinyCore
CORE_DIR       := $(AVR_CORE_PATH)/avr/cores/tiny
VARIANT_DIR    := $(AVR_CORE_PATH)/avr/variants/tinyX5   # tinyx5 = 25/45/85

## 3.  Tool-chain flags -------------------------------------------------------
COMMON_FLAGS := -mmcu=$(MCU) -DF_CPU=$(F_CPU) \
                -I$(CORE_DIR) -I$(VARIANT_DIR)

#  ATTinyCore is written for **C++14** (newer standards trip the “badAlloc”
#  guard in new.cpp).  C files stick with gnu11.
CFLAGS   := -std=gnu11    $(COMMON_FLAGS) -Os -ffunction-sections -fdata-sections -flto -Wl,--gc-sections
CXXFLAGS := -std=gnu++14  $(COMMON_FLAGS) -Os -ffunction-sections -fdata-sections -flto -Wl,--gc-sections \
			-fno-exceptions -fno-threadsafe-statics
LDFLAGS  := -mmcu=$(MCU)

## 4.  File layout ------------------------------------------------------------
OBJDIR    := build
TARGET    := $(OBJDIR)/firmware

USR_SRC        := $(wildcard src/*.cpp)
USR_OBJ        := $(patsubst src/%, $(OBJDIR)/%, $(USR_SRC:.cpp=.o))

CORE_C_SRC     := $(wildcard $(CORE_DIR)/*.c)
CORE_CPP_SRC   := $(wildcard $(CORE_DIR)/*.cpp)

CORE_C_OBJ     := $(patsubst $(CORE_DIR)/%, $(OBJDIR)/core/%, $(CORE_C_SRC:.c=.o))
CORE_CPP_OBJ   := $(patsubst $(CORE_DIR)/%, $(OBJDIR)/core/%, $(CORE_CPP_SRC:.cpp=.o))
CORE_OBJ       := $(CORE_C_OBJ) $(CORE_CPP_OBJ)
CORE_LIB       := $(CORE_DIR)/libcore.a

## 5.  Default goal -----------------------------------------------------------
.DEFAULT_GOAL := all
all: $(TARGET).hex

## 6.  Build rules ------------------------------------------------------------
# Create the two output folders the first time
$(OBJDIR) $(OBJDIR)/core:
	mkdir -p $@

# User code --------------------------------------------------------------
$(OBJDIR)/%.o: src/%.cpp | $(OBJDIR)
	avr-g++ $(CXXFLAGS) -c $< -o $@

# Core (C) ---------------------------------------------------------------
$(OBJDIR)/core/%.o: $(CORE_DIR)/%.c | $(OBJDIR)/core
	avr-gcc $(CFLAGS) -c $< -o $@

# Core (C++) -------------------------------------------------------------
$(OBJDIR)/core/%.o: $(CORE_DIR)/%.cpp | $(OBJDIR)/core
	avr-g++ $(CXXFLAGS) -c $< -o $@

# Core library ----------------------------------------------------------
$(CORE_LIB): $(CORE_OBJ)
	avr-gcc-ar rcs $@ $^

# Link -------------------------------------------------------------------
$(TARGET).elf: $(USR_OBJ) $(CORE_LIB)
	avr-gcc $(LDFLAGS) $^ -o $@

# Convert ELF → HEX ------------------------------------------------------
$(TARGET).hex: $(TARGET).elf
	avr-objcopy -O ihex -R .eeprom $< $@

## 7.  Flash --------------------------------------------------------------
PROGRAMMER ?= stk500v1   # or override: make flash PROGRAMMER=usbasp
PORT       ?= /dev/ttyACM0                      # /dev/ttyUSB0 if you use a serial bootloader

flash: $(TARGET).hex
	avrdude -p $(MCU) -c $(PROGRAMMER) -b 19200 -P $(PORT) -U flash:w:$<

## 8.  House-keeping ------------------------------------------------------
clean:
	rm -rf $(OBJDIR)

.PHONY: all flash clean

