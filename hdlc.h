// HDLC : decodeur bit a bit + encodeur. C pur, testable sur PC.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define HDLC_MAX 2048           // octets gardes par trame (FCS compris)

typedef struct {
    uint8_t  buf[HDLC_MAX];
    uint32_t len;               // octets recus (peut depasser HDLC_MAX)
    uint32_t nbits;             // bits de l'octet en cours
    uint8_t  cur, ones;
    uint16_t crc;
    bool     in_frame;
} hdlc_rx_t;

typedef enum { HDLC_NONE, HDLC_OK, HDLC_BAD } hdlc_evt_t;

static inline uint16_t hdlc_crc(uint16_t c, uint8_t b) {   // CRC-16/X-25
    c ^= b;
    for (int i = 0; i < 8; i++) c = (c & 1) ? (c >> 1) ^ 0x8408 : c >> 1;
    return c;
}

static inline void hdlc_open(hdlc_rx_t *h) {
    h->len = h->nbits = 0; h->cur = 0; h->crc = 0xFFFF; h->in_frame = true;
}

static inline void hdlc_reset(hdlc_rx_t *h) {
    hdlc_open(h); h->ones = 0; h->in_frame = false;
}

// A la fin d'une trame, buf/len restent valides jusqu'au bit suivant.
static inline hdlc_evt_t hdlc_bit(hdlc_rx_t *h, unsigned bit) {
    if (h->ones == 0xFF) { hdlc_open(h); h->ones = 0; }     // apres un fanion
    if (bit) {
        if (h->ones < 7) h->ones++;
        if (h->ones == 7) { h->in_frame = false; return HDLC_NONE; }   // abandon / repos
    } else {
        uint8_t n = h->ones;
        h->ones = 0;
        if (n == 5) return HDLC_NONE;                       // zero insere
        if (n == 6) {                                       // fanion 01111110
            hdlc_evt_t e = HDLC_NONE;
            // 7 bits du fanion (0 + six 1) ont deja ete empiles
            if (h->in_frame && h->len >= 4)
                e = (h->nbits == 7 && h->crc == 0xF0B8) ? HDLC_OK : HDLC_BAD;
            h->ones = 0xFF;
            return e;
        }
        if (n == 7) return HDLC_NONE;
    }
    if (!h->in_frame) return HDLC_NONE;
    h->cur = (h->cur >> 1) | (bit ? 0x80 : 0);              // poids faible en premier
    if (++h->nbits == 8) {
        if (h->len < HDLC_MAX) h->buf[h->len] = h->cur;
        h->len++;
        h->crc = hdlc_crc(h->crc, h->cur);
        h->nbits = 0;
    }
    return HDLC_NONE;
}

// Encode une trame ; complete le dernier octet avec des 1 (repos). Renvoie le nb d'octets.
static inline size_t hdlc_encode2(const uint8_t *d, size_t n, uint8_t *out, size_t max, int lead, int trail) {
    size_t nb = 0; unsigned ones = 0; uint16_t crc = 0xFFFF;
#define PUT(b) do { if (nb / 8 >= max) return 0; \
        if (!(nb & 7)) out[nb / 8] = 0; \
        if (b) { out[nb / 8] |= 1u << (nb & 7); } \
        nb++; } while (0)
#define FLAG() do { for (int i_ = 0; i_ < 8; i_++) PUT((0x7E >> i_) & 1); } while (0)
    while (lead-- > 0) FLAG();
    for (size_t i = 0; i < n + 2; i++) {
        uint8_t v;
        if (i < n) { v = d[i]; crc = hdlc_crc(crc, v); if (i == n - 1) crc = ~crc; }
        else v = (i == n) ? crc & 0xFF : crc >> 8;
        for (int k = 0; k < 8; k++) {
            unsigned b = (v >> k) & 1;
            PUT(b);
            if (b) { if (++ones == 5) { PUT(0); ones = 0; } } else ones = 0;
        }
    }
    while (trail-- > 0) FLAG();
    while (nb & 7) PUT(1);
#undef PUT
#undef FLAG
    return nb / 8;
}
static inline size_t hdlc_encode(const uint8_t *d, size_t n, uint8_t *out, size_t max) {
    return hdlc_encode2(d, n, out, max, 2, 2);
}
