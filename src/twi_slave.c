#include "twi_slave.h"
#include <avr/io.h>
#include <avr/interrupt.h>

#define SDA PB0
#define SCL PB2

volatile uint8_t twi_reg[NREGS];
static volatile uint8_t written;
static uint8_t own_addr, ptr, state, first;

enum { ST_ADDR, ST_SEND, ST_SEND_ACK_REQ, ST_SEND_ACK_CHECK, ST_RECV_REQ, ST_RECV };

#define USISR_CLR (_BV(USIOIF) | _BV(USIPF) | _BV(USIDC))

static void start_cond_mode(void) {       /* idle: wait for the next START */
    DDRB &= ~_BV(SDA);
    USICR = _BV(USISIE) | _BV(USIWM1) | _BV(USICS1);
    USISR = USISR_CLR;
}
static void send_ack(void)  { USIDR = 0; DDRB |=  _BV(SDA); USISR = USISR_CLR | (0x0E << USICNT0); }
static void read_ack(void)  { DDRB &= ~_BV(SDA); USIDR = 0; USISR = USISR_CLR | (0x0E << USICNT0); }
static void send_data(void) { DDRB |=  _BV(SDA); USISR = USISR_CLR; }
static void read_data(void) { DDRB &= ~_BV(SDA); USISR = USISR_CLR; }

void twi_init(uint8_t addr) {
    own_addr = addr;
    MCUCR |= _BV(PUD);                     /* no internal pull-ups: the bus is pulled to 3.3 V by the Pi */
    PORTB |= _BV(SDA) | _BV(SCL);          /* USI drives the lines open-drain */
    DDRB  |= _BV(SCL);
    DDRB  &= ~_BV(SDA);
    USICR = _BV(USISIE) | _BV(USIWM1) | _BV(USICS1);
    USISR = _BV(USISIF) | USISR_CLR;
}

uint8_t twi_poll_write(void) {
    /* USIPF is set by STOP and cleared by every following START, so with
       it set no transaction is in progress */
    if (written && (USISR & _BV(USIPF))) { written = 0; return 1; }
    return 0;
}

/* ~1 us per poll at 8 MHz: a real START finishes within half an SCL period */
#define START_TIMEOUT 2000

ISR(USI_START_vect) {
    /* The wait below can be long (slow master) or endless (floating or stuck
       bus), so let Timer0 run the PWM meanwhile. Disable our own interrupt
       first: USISIF stays set until the end and would re-enter. The start
       detector holds SCL low meanwhile, so no clock edge is missed. */
    USICR = _BV(USIWM1) | _BV(USICS1);
    sei();
    state = ST_ADDR;
    DDRB &= ~_BV(SDA);
    /* wait for SCL low (START complete) or SDA high (it was a STOP) */
    uint16_t n = START_TIMEOUT;
    while ((PINB & _BV(SCL)) && !(PINB & _BV(SDA)) && --n)
        ;
    cli();
    if (n && !(PINB & _BV(SDA)))            /* START: also hold SCL low on counter overflow */
        USICR = _BV(USISIE) | _BV(USIOIE) | _BV(USIWM1) | _BV(USIWM0) | _BV(USICS1);
    else                                    /* STOP, or noise: back to idle */
        USICR = _BV(USISIE) | _BV(USIWM1) | _BV(USICS1);
    USISR = _BV(USISIF) | USISR_CLR;
}

ISR(USI_OVF_vect) {
    switch (state) {
    case ST_ADDR: {
        uint8_t a = USIDR;
        if ((a >> 1) != own_addr) { start_cond_mode(); return; }
        if (a & 1) state = ST_SEND;
        else { state = ST_RECV_REQ; first = 1; }
        send_ack();
        return;
    }
    case ST_SEND_ACK_CHECK:
        if (USIDR) { start_cond_mode(); return; }    /* master NACK: read finished */
        /* master ACKed: send the next byte */
        __attribute__((fallthrough));
    case ST_SEND:
        USIDR = twi_reg[ptr];
        ptr = (ptr + 1) & (NREGS - 1);
        state = ST_SEND_ACK_REQ;
        send_data();
        return;
    case ST_SEND_ACK_REQ:
        state = ST_SEND_ACK_CHECK;
        read_ack();
        return;
    case ST_RECV_REQ:
        state = ST_RECV;
        read_data();
        return;
    case ST_RECV: {
        uint8_t d = USIDR;
        if (first) {
            ptr = d & (NREGS - 1);
            first = 0;
        } else {
            if (!((REGS_RO_MASK >> ptr) & 1)) { twi_reg[ptr] = d; written = 1; }
            ptr = (ptr + 1) & (NREGS - 1);
        }
        state = ST_RECV_REQ;
        send_ack();
        return;
    }
    }
}
