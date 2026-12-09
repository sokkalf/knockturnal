/*
 * Host test for src/twi_slave.c: replays the USI interrupt sequence a
 * master produces for register writes and reads.
 */
#include <stdio.h>
#include <string.h>
#include "../src/twi_slave.c"

uint8_t PORTB, DDRB, PINB, USIDR, USISR, USICR, MCUCR;
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

/* USISR flags are write-one-to-clear on the real chip; the mock is a plain
   variable, so drop the flags the firmware "cleared" after each call. */
#define FLAGS (_BV(USISIF) | _BV(USIOIF) | _BV(USIPF))
static void ovf(void)   { USI_OVF_vect(); USISR &= ~FLAGS; }
static void start(void) { PINB = 0; USI_START_vect(); USISR &= ~FLAGS; }     /* SCL low, SDA low */
static void stop(void)  { USISR |= _BV(USIPF); }
static int  ovf_enabled(void) { return USICR & _BV(USIOIE); }
static int  sda_driven(void) { return DDRB & _BV(SDA); }

/* master sends a byte; returns 1 if the slave ACKed */
static int mwrite(uint8_t b) {
    if (!ovf_enabled()) return 0;
    USIDR = b; ovf();               /* 8 bits shifted in */
    int ack = sda_driven() && USIDR == 0;    /* slave drives SDA low for the ACK bit */
    if (ack) ovf();                 /* ACK bit clocked */
    return ack;
}
/* master reads a byte and sends ACK (more) or NACK (last) */
static uint8_t mread(int more) {
    uint8_t b = USIDR; ovf();       /* 8 bits out, slave switches to read ACK */
    USIDR = more ? 0 : 1; ovf();    /* master ACK/NACK */
    return b;
}
static void write_regs(uint8_t addr, uint8_t reg, const uint8_t *d, int n) {
    start(); CHECK(mwrite(addr << 1)); CHECK(mwrite(reg));
    for (int i = 0; i < n; i++) CHECK(mwrite(d[i]));
    stop();
}
static void read_regs(uint8_t reg, uint8_t *d, int n) {
    start(); CHECK(mwrite(TWI_ADDR << 1)); CHECK(mwrite(reg));
    start(); CHECK(mwrite(TWI_ADDR << 1 | 1));   /* repeated start */
    for (int i = 0; i < n; i++) d[i] = mread(i < n - 1);
    stop();
}

int main(void) {
    twi_init(TWI_ADDR); USISR &= ~FLAGS;
    twi_reg[REG_VERSION] = FW_VERSION; twi_reg[REG_ID] = FW_ID;
    CHECK(MCUCR & _BV(PUD));

    /* multi-byte write, not committed until STOP */
    const uint8_t d[] = { 1, 255, 128, 0, 200, 10, 0x2C, 0x01 };
    start(); CHECK(mwrite(TWI_ADDR << 1)); CHECK(mwrite(REG_MODE));
    for (unsigned i = 0; i < sizeof d; i++) CHECK(mwrite(d[i]));
    CHECK(!twi_poll_write());
    stop();
    CHECK(twi_poll_write());
    CHECK(!twi_poll_write());
    CHECK(memcmp((const void *)twi_reg, d, sizeof d) == 0);

    /* read back with repeated start, auto-increment */
    uint8_t r[8] = {0};
    read_regs(REG_MODE, r, 8);
    CHECK(memcmp(r, d, 8) == 0);
    CHECK(!twi_poll_write());                      /* pointer-only write is not a change */
    read_regs(REG_VERSION, r, 2);
    CHECK(r[0] == FW_VERSION && r[1] == FW_ID);

    /* read-only registers are not writable */
    const uint8_t junk[] = { 0x55, 0x66 };
    write_regs(TWI_ADDR, REG_VERSION, junk, 2);
    CHECK(twi_reg[REG_VERSION] == FW_VERSION && twi_reg[REG_ID] == FW_ID);
    CHECK(!twi_poll_write());

    /* SDA low with SCL high that never completes (floating or stuck bus):
       the START handler must give up and go back to idle */
    PINB = _BV(SCL); USI_START_vect(); USISR &= ~FLAGS;
    CHECK(!ovf_enabled() && (USICR & _BV(USISIE)));
    /* STOP seen during the wait (SDA released first) */
    PINB = _BV(SCL) | _BV(SDA); USI_START_vect(); USISR &= ~FLAGS;
    CHECK(!ovf_enabled() && (USICR & _BV(USISIE)));
    CHECK(!twi_poll_write());

    /* pointer wraps at the end of the register file */
    const uint8_t w2[] = { 0xAA, 0x02 };
    write_regs(TWI_ADDR, REG_ID, w2, 2);           /* 0x0F is RO, then wraps to 0x00 */
    CHECK(twi_reg[REG_MODE] == 0x02);
    CHECK(twi_poll_write());

    /* another device's address is ignored, SDA released */
    start(); CHECK(!mwrite(0x40 << 1)); CHECK(!sda_driven()); CHECK(!ovf_enabled()); stop();
    CHECK(!twi_poll_write());

    /* a new START clears a pending STOP: commit waits for the second STOP */
    const uint8_t w3[] = { 7 };
    write_regs(TWI_ADDR, REG_RED, w3, 1);
    start(); CHECK(mwrite(TWI_ADDR << 1)); CHECK(!twi_poll_write());
    CHECK(mwrite(REG_GREEN)); CHECK(mwrite(9)); stop();
    CHECK(twi_poll_write());
    CHECK(twi_reg[REG_RED] == 7 && twi_reg[REG_GREEN] == 9);

    printf(fails ? "FAILED (%d)\n" : "all ok\n", fails);
    return fails != 0;
}
