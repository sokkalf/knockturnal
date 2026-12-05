###############################################################################
#  Knockturnal: ATtiny85 RGB notification LED (bare-metal avr-gcc)
#
#  make          build build/knockturnal.hex
#  make flash    upload via ISP (override PROGRAMMER / PORT / BAUD)
#  make fuses    8 MHz internal clock, no CKDIV8 (lfuse 0xE2)
#  make test     host-side unit tests
#  make clean
###############################################################################
MCU   ?= attiny85
F_CPU ?= 8000000UL

B      := build
SRC    := $(wildcard src/*.c) common/colour.c
OBJ    := $(patsubst %.c,$(B)/%.o,$(SRC))
CFLAGS := -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Os -std=gnu11 -Wall -Wextra \
          -ffunction-sections -fdata-sections -flto -Isrc -Icommon -I$(B)
LDFLAGS := -mmcu=$(MCU) -Os -flto -Wl,--gc-sections

all: $(B)/knockturnal.hex

$(B)/colour_luts.h: common/gen_luts.py
	@mkdir -p $(B)
	python3 $< $@

$(B)/%.o: %.c $(B)/colour_luts.h $(wildcard src/*.h common/*.h)
	@mkdir -p $(dir $@)
	avr-gcc $(CFLAGS) -c $< -o $@

$(B)/knockturnal.elf: $(OBJ)
	avr-gcc $(LDFLAGS) $^ -o $@

$(B)/knockturnal.hex: $(B)/knockturnal.elf
	avr-objcopy -O ihex -R .eeprom $< $@
	avr-size $<

# --- programming (Arduino as ISP by default) ---
PROGRAMMER ?= stk500v1
PORT       ?= /dev/ttyACM0
BAUD       ?= 19200
AVRDUDE    := avrdude -p $(MCU) -c $(PROGRAMMER) -P $(PORT) -b $(BAUD)

flash: $(B)/knockturnal.hex
	$(AVRDUDE) -U flash:w:$<

fuses:
	$(AVRDUDE) -U lfuse:w:0xE2:m

# --- host-side unit tests ---
$(B)/pwm_test: test/pwm_test.c src/pwm.c src/pwm.h
	@mkdir -p $(B)
	cc -O2 -Wall -Itest/mock -Isrc -o $@ $<

$(B)/twi_test: test/twi_test.c src/twi_slave.c src/twi_slave.h src/regs.h
	@mkdir -p $(B)
	cc -O2 -Wall -Itest/mock -Isrc -o $@ $<

test: $(B)/pwm_test $(B)/twi_test
	$(B)/pwm_test | tail -1
	$(B)/twi_test

clean:
	rm -rf $(B)

.PHONY: all flash fuses test clean
