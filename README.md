# Knockturnal

RGB notification LED: an ATtiny85 drives a common-anode RGB LED and is
controlled over I2C from a Raspberry Pi (Zero W).

- **Colour engine** (`common/`): sRGB input colour, perceptual (CIE L*)
  brightness and white balance, which together give accurate colours and
  even fades. Pulse and blink effects.
- **ATtiny85 firmware** (`src/`): ~12-bit dithered PWM and a USI I2C slave
  with a small register file.
- **Pi tool** (`tools/knockturnal.py`)
- **Uno test bench** (`testbench/`): the rig and camera tools used to calibrate
  the colour engine.

## Wiring

```
                 ATtiny85
     RESET  1 ┌────────┐ 8  VCC  (+5 V)
  B ← PB3   2 │        │ 7  PB2  SCL ── Pi GPIO3 (header pin 5)
  G ← PB4   3 │        │ 6  PB1  → R
       GND  4 └────────┘ 5  PB0  SDA ── Pi GPIO2 (header pin 3)
```

- LED common anode to +5 V; each cathode through a **1 kΩ** resistor to its
  pin (the white balance was measured with 1 kΩ at 5 V).
- 100 nF across VCC and GND, close to the chip.
- Power from the Pi: 5 V (header pin 2) and GND (pin 6). Run the ATtiny and
  the LED anode from the same supply.
- Don't add pull-ups to 5 V on SDA and SCL: the Pi's own 1.8 kΩ pull-ups to
  3.3 V are enough. The firmware turns off the ATtiny's internal pull-ups.

R and G use hardware PWM (Timer1). B is software PWM on PB3, because PB0/PB2
are needed for I2C, which leaves only two hardware PWM pins.

## Building and flashing

```sh
make            # build/knockturnal.hex
make test       # host-side unit tests (PWM modulator, I2C state machine)
make fuses      # once per chip: 8 MHz internal clock (lfuse 0xE2)
make flash      # Arduino as ISP on /dev/ttyACM0 by default
make flash PORT=/dev/ttyUSB0 PROGRAMMER=stk500v1 BAUD=19200
```

The firmware assumes 8 MHz. Without `make fuses` the chip runs at 1 MHz,
so everything runs 8× slower and the PWM flickers.

Arduino as ISP: D13 → pin 7 (SCK), D12 → pin 6 (MISO), D11 → pin 5 (MOSI),
D10 → pin 1 (RESET), and a 10 µF capacitor from RESET to GND on the Uno.
Disconnect the Pi while flashing, because the ISP shares the I2C pins.

At power-on the LED shows red, green, blue and white (0.4 s each), then goes
dark until it gets an I2C command.

## Raspberry Pi

Enable I2C (`raspi-config` → Interface Options → I2C), then:

```sh
pip install smbus2
i2cdetect -y 1                       # should show 23
./tools/knockturnal.py info
./tools/knockturnal.py colour ff8000 -b 200
./tools/knockturnal.py pulse 0000ff --period 3
./tools/knockturnal.py blink ff0000 --period 0.5
./tools/knockturnal.py off
```

**Clock stretching:** the USI slave holds SCL low briefly after each byte, and
the Pi's hardware I2C controller handles that badly. If you see NACKs,
`Remote I/O error` or corrupted reads, try these in order:

1. Slow the bus: `dtparam=i2c_arm_baudrate=10000` in `/boot/config.txt`.
2. Use the bit-banged driver, which supports stretching:
   `dtoverlay=i2c-gpio,bus=3,i2c_gpio_sda=23,i2c_gpio_scl=24`, with 4.7 kΩ
   pull-ups to 3.3 V on those pins, then `--bus 3`.

## Register map (I2C address 0x23)

The first byte of a write sets the register pointer; the following bytes are
stored with auto-increment. Changes take effect at STOP, so a multi-byte write
applies atomically.

| Reg | Name | |
|----|------|---|
| 0x00 | MODE | 0 solid, 1 pulse, 2 blink |
| 0x01–0x03 | RED, GREEN, BLUE | sRGB 0–255 |
| 0x04 | BRIGHT | perceptual brightness 0–255 |
| 0x05 | BRIGHT_MIN | trough brightness for pulse/blink |
| 0x06–0x07 | PERIOD | effect period in 10 ms units, little-endian |
| 0x08–0x0D | WB_R, WB_G, WB_B | white-balance gains, Q16 LE (RAM only) |
| 0x0E | VERSION | read-only |
| 0x0F | ID | read-only, 0x4B |
