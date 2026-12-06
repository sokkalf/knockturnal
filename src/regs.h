/*
 * I2C register map (7-bit address 0x23). The first byte of a write sets the
 * register pointer; following bytes are stored with auto-increment. Reads
 * continue from the pointer. Writes take effect at the I2C STOP, so a
 * multi-byte update is applied atomically.
 */
#pragma once

#define TWI_ADDR        0x23

#define REG_MODE        0x00    /* 0 solid, 1 pulse, 2 blink */
#define REG_RED         0x01    /* sRGB 0..255 */
#define REG_GREEN       0x02
#define REG_BLUE        0x03
#define REG_BRIGHT      0x04    /* perceptual brightness 0..255 */
#define REG_BRIGHT_MIN  0x05    /* trough brightness for pulse/blink */
#define REG_PERIOD_L    0x06    /* effect period, 10 ms units, little-endian */
#define REG_PERIOD_H    0x07
#define REG_WB_R_L      0x08    /* white-balance gains, Q16 little-endian (RAM only) */
#define REG_WB_R_H      0x09
#define REG_WB_G_L      0x0A
#define REG_WB_G_H      0x0B
#define REG_WB_B_L      0x0C
#define REG_WB_B_H      0x0D
#define REG_VERSION     0x0E    /* read-only */
#define REG_ID          0x0F    /* read-only, 0x4B ('K') */

#define NREGS           16
#define REGS_RO_MASK    ((1u << REG_VERSION) | (1u << REG_ID))
#define FW_VERSION      1
#define FW_ID           0x4B
