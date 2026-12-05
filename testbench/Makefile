# Uno test bench (bare-metal ATmega328P), shares the colour engine in ../common
PORT ?= /dev/ttyUSB0
B    := build
CFLAGS = -mmcu=atmega328p -DF_CPU=16000000UL -Os -Wall -std=gnu11 -I../common -I$(B)

all: $(B)/uno_pwm.hex
$(B)/colour_luts.h: ../common/gen_luts.py
	@mkdir -p $(B)
	python3 $< $@
$(B)/uno_pwm.elf: uno_pwm.c ../common/colour.c ../common/colour.h $(B)/colour_luts.h
	avr-gcc $(CFLAGS) -o $@ uno_pwm.c ../common/colour.c
$(B)/uno_pwm.hex: $(B)/uno_pwm.elf
	avr-objcopy -O ihex $< $@ && avr-size $<
flash: $(B)/uno_pwm.hex
	avrdude -q -q -p atmega328p -c arduino -P $(PORT) -b 115200 -U flash:w:$<
clean:
	rm -rf $(B)
.PHONY: all flash clean
