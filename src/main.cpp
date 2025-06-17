#include <Arduino.h>

#define I2C_ADDR 0x23
volatile uint8_t rgb[3]   = {0, 0, 0};
volatile uint8_t mode     = 2;


void setRGB(uint8_t r, uint8_t g, uint8_t b, uint8_t br = 255) {
  // global brightness scaling
  r = (uint16_t)r * br / 255;
  g = (uint16_t)g * br / 255;
  b = (uint16_t)b * br / 255;
  analogWrite(0, 255 - r);   // sink current (active-low)
  analogWrite(1, 255 - g);
  analogWrite(4, 255 - b);
}

void setup() {
  // -- PWM outputs -------------------------------------------------
  pinMode(0, OUTPUT);   // PB0
  pinMode(1, OUTPUT);   // PB1
  pinMode(4, OUTPUT);   // PB4

  // Use fast-PWM 500 Hz (default analogWrite on ATtiny85 @8 MHz)
  analogWrite(0, 0); analogWrite(1, 0); analogWrite(4, 0);

  // -- I2C slave ---------------------------------------------------
}

void loop() {
  static uint16_t t = 0;          // millis / 10

  switch (mode) {
    case 0: // solid colour
      setRGB(rgb[0], rgb[1], rgb[2]);
      delay(20);
      break;

    case 1: // blink 1 Hz
      setRGB(rgb[0], rgb[1], rgb[2], (t % 100 < 50) ? 255 : 0);
      delay(10);
      break;

    case 2: { // breathing (~3 s period)
      float phase = (t % 300) / 300.0F;
      float brightness = 0.5F - 0.5F * cos(phase * TWO_PI); // 0–1
      setRGB(rgb[0], rgb[1], rgb[2], brightness * 255);
      delay(10);
      break;
    }

    default:
      mode = 0;
  }
  t++;
}

