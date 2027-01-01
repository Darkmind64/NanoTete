// NanoTete - tete de nanoreseau Thomson (Raspberry Pi Pico 2 W)
// Coeur 1 : ligne et protocole (server.h). Coeur 0 : USB, WiFi, page web.
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/pio.h"
#include "hardware/dma.h"
#include "hardware/clocks.h"
#include "hardware/spi.h"
#include "hardware/i2c.h"
#include "hdlc.h"
#include "hardware/watchdog.h"
#include <stdarg.h>
#include "nr.pio.h"
#include "net.h"
void out(const char *fmt, ...);
#define RAPIDE __not_in_flash("ligne")
#define RAPIDE_D __attribute__((section(".data.ligne")))
// Copies depuis la RAM : celles de la bibliotheque sont en flash, et le coeur 0 peut en vider le cache au mauvais moment
#define SANS_LIB __attribute__((noinline, optimize("no-tree-loop-distribute-patterns")))
__not_in_flash("ligne") SANS_LIB static void *copie_ram(void *d, const void *s, size_t n) {
    uint8_t *a = d; const uint8_t *b = s;
    for (; n >= 4; n -= 4, a += 4, b += 4) __builtin_memcpy(a, b, 4);
    while (n--) *a++ = *b++;
    return d;
}
__not_in_flash("ligne") SANS_LIB static void *remplit_ram(void *d, int v, size_t n) { uint8_t *a = d; while (n--) *a++ = v; return d; }
#define memcpy(d, s, n) copie_ram(d, s, n)
__not_in_flash("ligne") static void attend_us(uint32_t n) { uint32_t t = time_us_32(); while (time_us_32() - t <= n) tight_loop_contents(); }
#define memset(d, v, n) remplit_ram(d, v, n)
static void cap_arm(void);
static volatile bool cap_auto;                     // analyseur : attend un rate
#ifndef SIM
#define CAPTURE_ARME() do { if (cap_auto) cap_arm(); } while (0)
#define CAPTURE_FIGE() (cap_auto = false)
#endif
#include "server.h"
#ifndef SIM
#include "pico/cyw43_arch.h"
#include "pico/flash.h"
#include "hardware/flash.h"
#include "hardware/structs/qmi.h"
#endif

#define PIN_RXD 2       // RO transceiver DONNEES
#define PIN_RXC 3       // RO transceiver HORLOGE
#define PIN_TXD 4       // DI transceiver DONNEES
#define PIN_TXC 5       // DI transceiver HORLOGE
#define PIN_DE  6       // DE des deux transceivers (tirage 680 ohms a la masse avec les modules MAX485)
#define PIN_LRX 10      // temoins de la carte NanoTete : reception, emission, serveur pret
#define PIN_LTX 11
#define PIN_LOK 12

#define BITRATE   500000
#define SILENCE_US 20   // plus de front d'horloge depuis ce delai => fin de salve
// ---- anneau DMA : 1 octet par bit recu ----
#define RING_BITS 15
#define RING_SIZE (1u << RING_BITS)
static uint8_t ring[RING_SIZE] __attribute__((aligned(RING_SIZE)));
static int rx_dma;
#ifdef SIM
#define RX_COUNT 0xffffffffu    // RP2040 : pas de mode sans fin
#else
#define RX_COUNT dma_encode_endless_transfer_count()
#endif

// ---- file d'evenements coeur 1 -> coeur 0 ----
typedef enum { EV_FRAME, EV_BURST, EV_ECHO, EV_OVERRUN, EV_LOOP, EV_TX, EV_SRV, EV_EMU } ev_type_t;
typedef struct { uint32_t t, a, b, len; uint8_t type, ok, inv; } ev_t;
#define Q_SIZE 32768u                // puissance de 2
static uint8_t q[Q_SIZE];
static volatile uint32_t q_w, q_r, q_lost;

static volatile uint32_t page_vue;                 // derniere lecture du suivi par une page
static volatile bool tete_on = true, want_loop, want_bus, verbeux = true;
static uint32_t edges[2];          // fronts vus sur GP2 / GP3 (au moins un par passage)
static hdlc_rx_t dec[2];        // polarite normale / inversee
static uint8_t loopbuf[256], txlong[1600];
static uint sm_rx, sm_tx;

static void q_copy(uint32_t pos, const void *src, uint32_t n) {
    const uint8_t *s = src;
    uint32_t p = pos % Q_SIZE, k = MIN(n, Q_SIZE - p);
    if (!n) return;
    memcpy(q + p, s, k);
    memcpy(q, s + k, n - k);
}
__not_in_flash("ligne") static void q_push(const ev_t *e, const uint8_t *data) {
    uint32_t w = q_w, need = sizeof *e + e->len;
    if (Q_SIZE - (w - q_r) < need) { q_lost = q_lost + 1; return; }
    q_copy(w, e, sizeof *e);
    if (e->len) q_copy(w + sizeof *e, data, e->len);
    __dmb();
    q_w = w + need;
}
static void q_read(uint32_t pos, void *dst, uint32_t n) {
    uint8_t *d = dst;
    uint32_t p = pos % Q_SIZE, k = MIN(n, Q_SIZE - p);
    memcpy(d, q + p, k);
    memcpy(d + k, q, n - k);
}

// ---- emission ----
static void tx_wait_idle(void) {
    while (!pio_sm_is_tx_fifo_empty(pio1, sm_tx)) tight_loop_contents();
    pio1->fdebug = 1u << (PIO_FDEBUG_TXSTALL_LSB + sm_tx);
    while (!(pio1->fdebug & (1u << (PIO_FDEBUG_TXSTALL_LSB + sm_tx)))) tight_loop_contents();
}
__not_in_flash("ligne") static void tx_bytes(const uint8_t *d, size_t n) {
    for (size_t i = 0; i < n; i++) pio_sm_put_blocking(pio1, sm_tx, d[i]);
    tx_wait_idle();
}

// ---- ligne, cote coeur 1 ----
static uint32_t rd, t_last;
static volatile uint32_t rx_ok, rx_faux, rx_inv;    // trames recues : valides, controle faux, donnees inversees
static volatile uint32_t tx_nb, c1_ms;              // trames emises ; dernier passage du coeur 1
static uint8_t inv_ok;
static uint32_t ring_wr(void) { return (dma_hw->ch[rx_dma].write_addr - (uintptr_t)ring) & (RING_SIZE - 1); }

__not_in_flash("ligne") static void log_frame(uint8_t type, const uint8_t *d, uint32_t len, bool ok, bool inv) {
    if (!verbeux || s_muet) return;
    ev_t e = { .t = time_us_32(), .a = len, .type = type, .ok = ok, .inv = inv, .len = MIN(len, 64u) };
    q_push(&e, d);
}
// Oublie ce que nous venons d'emettre (nous nous relisons sur le bus)
__not_in_flash("ligne") static void rx_flush(void) {
    attend_us(3);
    rd = ring_wr();
    hdlc_reset(&dec[0]); hdlc_reset(&dec[1]);
    t_last = time_us_32();
}
// Traite les bits recus ; renvoie true des qu'une trame valide est dans dec[0]
static bool __not_in_flash_func(rx_poll)(void) {
    uint32_t wr = ring_wr();
    if (wr == rd) return false;
    t_last = time_us_32();
    while (rd != wr) {
        unsigned bit = ring[rd] & 1;
        rd = (rd + 1) & (RING_SIZE - 1);
        hdlc_evt_t r = hdlc_bit(&dec[0], bit), i = hdlc_bit(&dec[1], !bit);
        if (i == HDLC_OK) { inv_ok = 1; rx_inv++; log_frame(EV_FRAME, dec[1].buf, dec[1].len, true, true); }
        if (r == HDLC_BAD && !inv_ok && dec[0].len > 4) { rx_faux++; log_frame(EV_FRAME, dec[0].buf, dec[0].len, false, false); }
        if (r == HDLC_OK) { inv_ok = 0; rx_ok++; return true; }
    }
    return false;
}
__not_in_flash("ligne") static void wait_silence(uint32_t us) {
    while (true) {
        uint32_t wr = ring_wr();
        if (wr != rd) { rd = wr; t_last = time_us_32(); }
        else if (time_us_32() - t_last >= us) return;
    }
}
__not_in_flash("ligne") static void tx_frame(const uint8_t *bits, size_t n, uint32_t gap) {
    wait_silence(gap);
    gpio_put(PIN_DE, 1);
    tx_bytes(bits, n);
    gpio_put(PIN_DE, 0);
    rx_flush();
    tx_nb = tx_nb + 1;
}
static size_t longlen, longraw;
static uint8_t longhead[64];
__not_in_flash("ligne") void hal_send3(uint8_t dst, uint8_t ctrl, uint32_t gap, int lead) {
    uint8_t f[3] = { dst, ctrl, 0 }, b[64];
    size_t n = hdlc_encode2(f, 3, b, sizeof b, lead, 4);
    tx_frame(b, n, gap);
    log_frame(EV_TX, f, 3, true, false);
}
__not_in_flash("ligne") void hal_prep(const uint8_t *d, size_t n, int lead) {
    longraw = n;
    memcpy(longhead, d, MIN(n, sizeof longhead));
    longlen = hdlc_encode2(d, n, txlong, sizeof txlong, lead, 4);
}
__not_in_flash("ligne") void hal_fire(uint32_t gap) {
    tx_frame(txlong, longlen, gap);
    log_frame(EV_TX, longhead, longraw, true, false);
}
__not_in_flash("ligne") void hal_echo_tx(uint32_t gap, uint32_t len) {
    static uint8_t fl[64];
    size_t n = MIN(len * R.debit / 8000, sizeof fl);
    memset(fl, 0x7E, n);
    tx_frame(fl, n, gap);
}
__not_in_flash("ligne") bool hal_echo_rx(uint32_t timeout) {
    uint32_t t0 = time_us_32(), nb = 0, rd0 = rd;
    s_echo = 0;
    while (nb < 5) {
        uint32_t wr = ring_wr();
        nb += (wr - rd) & (RING_SIZE - 1);
        if (wr != rd) { if (!s_echo) { s_echo = 1; s_delai = MIN(time_us_32() - t0, 65535u); } rd = wr; t_last = time_us_32(); }
        if (time_us_32() - t0 > timeout) { s_echo = 0; return false; }
    }
    wait_silence(8);
    s_echo = (rd - rd0) & (RING_SIZE - 1);
    hdlc_reset(&dec[0]); hdlc_reset(&dec[1]);
    return true;
}
__not_in_flash("ligne") int hal_recv(uint8_t *b, size_t max, uint32_t timeout) {
    uint32_t t0 = time_us_32();
    while (time_us_32() - t0 < timeout) {
        if (!rx_poll()) continue;
        size_t n = dec[0].len - 2;
        log_frame(EV_FRAME, dec[0].buf, dec[0].len, true, false);
        if (dec[0].buf[0] || n > max) continue;
        memcpy(b, dec[0].buf, n);
        return n;
    }
    return -1;
}
__not_in_flash("ligne") void hal_wait(uint32_t us) { attend_us(us); rx_flush(); }
void hal_evt(uint8_t type, uint8_t poste, uint32_t a, uint32_t b, const char *txt) {
    ev_t e = { .t = time_us_64() / 1000, .a = a, .b = b, .type = EV_SRV, .ok = type, .inv = poste, .len = 64 };
    char s[64]; strncpy(s, txt, 63); s[63] = 0;     // un long message ne doit pas deborder chez le lecteur
    e.len = strlen(s) + 1;
    q_push(&e, (const uint8_t *)s);
}
static void emu_note(bool tx, const uint8_t *b, uint32_t garde, uint32_t total) {      // trame reconstituee d'un poste emule
    ev_t e = { .t = time_us_32(), .a = total, .len = garde, .type = EV_EMU, .ok = tx };
    if (verbeux) q_push(&e, b);
}
#ifdef SIM
static void ui_poll(void);
void hal_heure(uint8_t h[7]) { memset(h, 0, 7); }
#else
// ---- horloge : secondes locales depuis 1970, donnees par Internet ou par la page web ----
static volatile int64_t h_base;                 // heure UTC a l'instant 0 du Pico, 0 : inconnue
void heure_regle(unsigned long utc) { h_base = (int64_t)utc - (int64_t)(time_us_64() / 1000000); }
bool heure_connue(void) { return h_base != 0; }
bool hal_date(uint8_t h[7]) { hal_heure(h); return h_base != 0; }
static void h_date(uint32_t jours, int *a, int *m, int *j) {        // jours depuis 1970 -> date civile
    uint32_t z = jours + 719468, era = z / 146097, d = z - era * 146097, y = (d - d / 1460 + d / 36524 - d / 146096) / 365;
    uint32_t q = d - (365 * y + y / 4 - y / 100), mp = (5 * q + 2) / 153;
    *j = q - (153 * mp + 2) / 5 + 1; *m = mp < 10 ? mp + 3 : mp - 9; *a = y + era * 400 + (*m <= 2);
}
static int h_dimanche(int j, int js) { return j - (js + 7) % 7; }
void hal_heure(uint8_t h[7]) {
    uint64_t us = time_us_64();
    uint32_t t = (h_base ? h_base : 1767225600) + us / 1000000;
    int a, m, j; h_date(t / 86400, &a, &m, &j);
    int js = (t / 86400 + 4) % 7, hr = t % 86400 / 3600;            // 0 : dimanche
    int dd = h_dimanche(j, js);                                     // date du dernier dimanche passe
    bool ete = m > 3 && m < 10;
    if (m == 3) ete = dd > 24 && (dd != j || hr >= 1);
    if (m == 10) ete = !(dd > 24 && (dd != j || hr >= 1));
    t += R.fuseau * 900 + (ete && R.ete ? 3600 : 0);                // heure d'ete europeenne
    h_date(t / 86400, &a, &m, &j);
    h[0] = j; h[1] = m; h[2] = a % 100; h[3] = t % 86400 / 3600; h[4] = t % 3600 / 60; h[5] = t % 60; h[6] = us / 100000 % 10;
}
// ---- disques en flash, le coeur 0 est suspendu pendant les ecritures ----
// Blocs 0 a 495 : 0x200000 a 0x3EFFFF. Blocs 496 a 687 : 0x140000 a 0x1FFFFF, pris a l'ancien depot de mise a jour.
#define FS_OFF(b) ((b) < 496 ? 0x200000u + (b) * 4096 : 0x140000u + ((b) - 496) * 4096)
static bool w_arret;                             // coeur 1 arrete : mise a jour en cours
typedef struct { uint32_t o; const uint8_t *d; uint32_t n; } fl_t;
static void fl_go(void *p) { fl_t *f = p; if (f->d) flash_range_program(f->o, f->d, f->n); else flash_range_erase(f->o, f->n); }
static void fl_fait(fl_t *f) { if (w_arret) { uint32_t s = save_and_disable_interrupts(); fl_go(f); restore_interrupts(s); } else flash_safe_execute(fl_go, f, 1000); }
void flash_efface(uint32_t off) { fl_t f = { off, NULL, 4096 }; fl_fait(&f); }
void flash_page(uint32_t off, const uint8_t *p) { fl_t f = { off, p, 256 }; fl_fait(&f); }
static int bd_read(const struct lfs_config *c, lfs_block_t b, lfs_off_t o, void *d, lfs_size_t n) { (void)c; memcpy(d, (const uint8_t *)XIP_BRUT + FS_OFF(b) + o, n); return 0; }
static int bd_prog(const struct lfs_config *c, lfs_block_t b, lfs_off_t o, const void *d, lfs_size_t n) {
    (void)c; fl_t f = { FS_OFF(b) + o, d, n };
    return flash_safe_execute(fl_go, &f, 1000) == PICO_OK ? 0 : LFS_ERR_IO;
}
static int bd_erase(const struct lfs_config *c, lfs_block_t b) { (void)c; fl_t f = { FS_OFF(b), NULL, 4096 }; return flash_safe_execute(fl_go, &f, 1000) == PICO_OK ? 0 : LFS_ERR_IO; }
static int bd_sync(const struct lfs_config *c) { (void)c; return 0; }
static uint8_t bd_rb[512], bd_pb[512], bd_lb[128] __attribute__((aligned(4)));
static const struct lfs_config FS_CFG = { .read = bd_read, .prog = bd_prog, .erase = bd_erase, .sync = bd_sync, .read_size = 1, .prog_size = 256,
    .block_size = 4096, .block_count = 0, .cache_size = 512, .lookahead_size = 128, .block_cycles = 500, .read_buffer = bd_rb, .prog_buffer = bd_pb, .lookahead_buffer = bd_lb };
// ---- reglages ----
#define REG_OFF 0x3F3000u
static uint32_t reg_crc(const reglages_t *r) { uint32_t c = ~0u; const uint8_t *p = (const uint8_t *)r; for (size_t i = 0; i < offsetof(reglages_t, crc); i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); } return ~c; }
static reglages_t reg_neuf; static bool reg_garde;
static void reg_ligne(void) {                        // sans effet sur les broches tant que les automates ne sont pas lances
    gpio_set_inover(PIN_RXC, R.horloge ? GPIO_OVERRIDE_INVERT : GPIO_OVERRIDE_NORMAL);
    gpio_set_outover(PIN_TXC, R.horloge ? GPIO_OVERRIDE_INVERT : GPIO_OVERRIDE_NORMAL);
    pio_sm_set_clkdiv(pio1, sm_tx, (float)clock_get_hz(clk_sys) / (R.debit * 4000.0f));
}
static void reg_charge(void) {
    reglages_t r; memcpy(&r, (const uint8_t *)XIP_BRUT + REG_OFF, sizeof r);
    if (reg_valide(&r) && r.crc == reg_crc(&r)) R = r;
    tete_on = R.tete; verbeux = R.trames;
}
void hal_ext_monte(void);
static int reg_applique(void) {                     // coeur 1, entre deux echanges
    reg_neuf.magic = REG_MAGIC; reg_neuf.crc = reg_crc(&reg_neuf);
    if (!reg_valide(&reg_neuf)) return E_PARAM;
    if (reg_neuf.tete != R.tete) tete_on = reg_neuf.tete;
    if (reg_neuf.trames != R.trames) verbeux = reg_neuf.trames;
    bool ext = reg_neuf.ext != R.ext || reg_neuf.i2c != R.i2c;
    R = reg_neuf;
    reg_ligne();
    if (ext) hal_ext_monte();
    if (reg_garde) {
        static uint8_t pg[256]; memset(pg, 0xFF, sizeof pg); memcpy(pg, &R, sizeof R);
        flash_efface(REG_OFF); flash_page(REG_OFF, pg);
        if (memcmp((const uint8_t *)XIP_BRUT + REG_OFF, &R, sizeof R)) return E_DISQUE_ERR;
    }
    return 0;
}
size_t reglages_json(char *b, size_t max) { return reg_json(&R, b, max); }
void reglages_debut(bool d) { if (d) reg_defauts(&reg_neuf); else reg_neuf = R; }
bool reglages_pose(const char *n, const char *v) { return reg_pose(&reg_neuf, n, v); }
const char *reg_hote(void) { return R.nom; }
bool reg_voyant(void) { return R.voyant; }
bool reg_ntp(void) { return R.ntp; }
// ---- extension : carte SD sur SPI0, memoires sur I2C0 ; voir docs/MATERIEL.md ----
#define PIN_MISO 16
#define PIN_CS   17
#define PIN_SCK  18
#define PIN_MOSI 19
#define PIN_SDA  20
#define PIN_SCL  21
#include "extension.h"
static uint8_t ext_spi(uint8_t v) { uint8_t r; spi_write_read_blocking(spi0, &v, &r, 1); return r; }
static void ext_cs(bool a) { gpio_put(PIN_CS, !a); }
static void ext_vitesse(bool r) { spi_set_baudrate(spi0, r ? 10000000 : 400000); }
static uint32_t ext_ms(void) { return time_us_64() / 1000; }
static bool ext_i2c_lit(uint8_t a, uint16_t o, uint8_t *b, size_t n) {
    uint8_t h[2] = { o >> 8, o };
    return i2c_write_timeout_us(i2c0, a, h, 2, true, 2000) == 2 && i2c_read_timeout_us(i2c0, a, b, n, false, 2000 + n * 100) == (int)n;
}
static bool ext_i2c_ecrit(uint8_t a, uint16_t o, const uint8_t *b, size_t n) {
    uint8_t h[66] = { o >> 8, o }; memcpy(h + 2, b, n);
    if (i2c_write_timeout_us(i2c0, a, h, n + 2, false, 2000 + n * 100) != (int)n + 2) return false;
    for (uint32_t t = time_us_32(); time_us_32() - t < 20000; ) if (i2c_write_timeout_us(i2c0, a, h, 2, false, 1000) == 2) return true;     // la memoire se tait pendant qu'elle ecrit
    return false;
}
static const struct lfs_config *ext_la(void) {       // prepare les broches et cherche le materiel
    static int pose;
    if (R.ext == 1 && pose != 1) {
        spi_init(spi0, 400000);
        gpio_set_function(PIN_MISO, GPIO_FUNC_SPI); gpio_set_function(PIN_SCK, GPIO_FUNC_SPI); gpio_set_function(PIN_MOSI, GPIO_FUNC_SPI); gpio_pull_up(PIN_MISO);
        gpio_init(PIN_CS); gpio_put(PIN_CS, 1); gpio_set_dir(PIN_CS, GPIO_OUT);
    }
    if (R.ext == 2 && pose != 2) { i2c_init(i2c0, 400000); gpio_set_function(PIN_SDA, GPIO_FUNC_I2C); gpio_set_function(PIN_SCL, GPIO_FUNC_I2C); gpio_pull_up(PIN_SDA); gpio_pull_up(PIN_SCL); }
    pose = R.ext; ext_blocs = 0;
    return ext_detecte(R.ext, R.i2c) ? &ext_cfg : NULL;
}
void hal_ext_monte(void) {
    for (int i = 0; i < NB_OUVERTS; i++) if (f_ouv[i].used && f_vol(f_ouv[i].ch) == &fs2) f_fermer(&f_ouv[i]);
    if (f_ext == X_PRET) { lfs_unmount(&fs2); f_ext = X_ABSENT; }
    f_ext_monte(ext_la());
}
int hal_ext_formate(void) { const struct lfs_config *c = ext_la(); return f_ext_formate(c, ext_blocs); }
uint32_t hal_ext_ko(void) { return ext_blocs * (ext_cfg.block_size / 1024); }
// ---- travaux du coeur 0 (page web) executes par le coeur 1 ----
static travail_t *volatile w_trav;
static volatile bool w_fini;
uint8_t tampon[TAMPON];
uint32_t travail_pos;
bool travail_libre(void) { return !w_trav; }
// Une trame dure 1 ms ou moins : chaque passage allume 40 ms puis eteint 40 ms, pour que l'oeil le voie
static void leds(void) {
    static struct { uint32_t vu, t; bool on; } l[2];
    uint32_t ms = time_us_64() / 1000, nb[2] = { rx_ok, tx_nb };
    for (int i = 0; i < 2; i++) {
        if (ms - l[i].t < 40) continue;
        bool on = !l[i].on && nb[i] != l[i].vu;
        if (on || l[i].on) { l[i].t = ms; l[i].on = on; l[i].vu = nb[i]; gpio_put(i ? PIN_LTX : PIN_LRX, on); }
    }
    static uint32_t act, t_act;                     // pret : tete active et coeur 1 vivant ; sinon clignote
    uint32_t a = c1_ms + nb[0] + nb[1];
    if (a != act) { act = a; t_act = ms; }
    gpio_put(PIN_LOK, (tete_on && c1_ms && ms - t_act < 2000) || (ms >> 8 & 1));
}
int travail(int op, int n, const char *a, const char *b, uint32_t *len) {
    static travail_t j;
    uint32_t pos = travail_pos; travail_pos = 0;
    if (w_arret || w_trav) return -2;               // coeur 1 arrete, ou encore sur un travail trop long
    memset(&j, 0, sizeof j);
    j.op = op; j.n = n; j.buf = tampon; j.max = TAMPON; j.len = *len; j.pos = pos; j.fs = &FS_CFG;
    snprintf(j.a, sizeof j.a, "%s", a ? a : ""); snprintf(j.b, sizeof j.b, "%s", b ? b : "");
    w_fini = false; __dmb(); w_trav = &j;
    for (uint32_t t0 = time_us_32(); !w_fini; ) { watchdog_update(); leds(); if (time_us_32() - t0 > 30000000) return -2; }
    __dmb();
    *len = j.len;
    return j.res;
}
int reglages_fin(bool g) { uint32_t z = 0; reg_garde = g; return travail(J_REGLE, 0, "", "", &z); }
#endif

#ifndef SIM
static uint32_t t_calme;
#endif
static void __not_in_flash_func(core1_main)(void) {
#ifndef SIM
    f_init(&FS_CFG);
    if (R.ext) hal_ext_monte();
#endif
    rx_flush();
    while (true) {
#ifdef SIM
        ui_poll();
#else
        if (w_trav) {
            travail_t *j = w_trav;
            __dmb();
            if (j->op == J_CONFIRME) { gardien_confirme(); j->res = 0; } else if (j->op == J_REGLE) j->res = reg_applique();
            else { j->res = j_faire(j); if (j->op == J_POSTE && !j->res) postes[j->n & 31].vu_ms = time_us_64() / 1000; }
            w_trav = NULL; __dmb(); w_fini = true;
            rx_flush();
        }
#endif
        static uint32_t t_pres;
#ifndef SIM
        static uint32_t t_fond, t_ech;              // travaux de fond quand plus rien ne passe sur la ligne
        uint32_t maint = time_us_64() / 1000;
        c1_ms = maint;
        if (rx_ok + rx_faux != t_ech) { t_ech = rx_ok + rx_faux; t_calme = maint; }
        if (maint - t_fond > 50) { t_fond = maint; if (a_fond(maint, maint - t_calme)) { t_fond = time_us_64() / 1000; rx_flush(); } }
#endif
        if (time_us_32() >> 18 != t_pres) {         // 4 fois par seconde, si une page est ouverte
            t_pres = time_us_32() >> 18;
            uint32_t ms = time_us_64() / 1000;
            for (int i = 1; i < 32; i++) if (s_ailleurs[i]) s_ailleurs[i]--;
            if (tete_on && R.presence && page_vue && ms - page_vue < 8000 && s_presence(ms)) rx_flush();
        }
        if (rx_poll()) {
            uint32_t len = dec[0].len;
            uint8_t d = dec[0].buf[0], c = dec[0].buf[1], p = dec[0].buf[2];
            log_frame(EV_FRAME, dec[0].buf, len, true, false);
            if (tete_on && len == 5 && !d && (c & 0xF0) == 0xF0) { s_appel(c, p, 0); if (p && p < 32) postes[p].vu_ms = time_us_64() / 1000; }
            else if (len == 5 && d && p && p < 32 && (c & 0xF0) == 0xF0) { s_ailleurs[p] = 8; postes[p].vu_ms = time_us_64() / 1000; }    // 2 s
        }
        if (want_loop || want_bus) {                // essais : on se relit, sans rx_flush
            bool bus = want_bus;
            uint8_t f[63] = { bus ? 31 : 0, 0, 1 };
            memcpy(f + 3, "NANOTETE TEST BUS", 17);
            size_t n = hdlc_encode(f, bus ? 20 : 63, loopbuf, sizeof loopbuf);
            ev_t e = { .t = time_us_32(), .type = EV_LOOP, .ok = bus };
            q_push(&e, NULL);
            if (bus) { gpio_put(PIN_DE, 1); attend_us(5); }
            tx_bytes(loopbuf, n);
            attend_us(3);
            gpio_put(PIN_DE, 0);
            want_loop = want_bus = false;
        }
    }
}

// ---- analyseur logique ----
#ifndef SIM
#define CAP_WORDS 8192u             // 131072 echantillons = 26 ms a 5 MHz
static uint32_t *cap;              // reserve seulement si on s'en sert
static uint sm_cap, off_cap;
static int cap_dma = -1;
static bool cap_armed;
static void cap_arm(void) {
    if (!cap && !(cap = malloc(CAP_WORDS * 4))) { out("memoire insuffisante\n"); return; }
    if (cap_dma < 0) {
        off_cap = pio_add_program(pio0, &nr_cap_program);
        sm_cap = pio_claim_unused_sm(pio0, true);
        cap_dma = dma_claim_unused_channel(true);
    }
    pio_sm_set_enabled(pio0, sm_cap, false);
    dma_channel_abort(cap_dma);
    pio_sm_config c = nr_cap_program_get_default_config(off_cap);
    sm_config_set_in_pins(&c, PIN_RXD);
    sm_config_set_in_shift(&c, true, true, 32);
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_RX);
    sm_config_set_clkdiv(&c, (float)clock_get_hz(clk_sys) / 5e6f);
    pio_sm_init(pio0, sm_cap, off_cap, &c);
    dma_channel_config d = dma_channel_get_default_config(cap_dma);
    channel_config_set_read_increment(&d, false);
    channel_config_set_write_increment(&d, true);
    channel_config_set_dreq(&d, pio_get_dreq(pio0, sm_cap, false));
    dma_channel_configure(cap_dma, &d, cap, &pio0->rxf[sm_cap], CAP_WORDS, true);
    cap_armed = true;
    pio_sm_set_enabled(pio0, sm_cap, true);
}
bool cap_ready(void) { return cap_armed && !cap_auto && !dma_channel_is_busy(cap_dma); }
size_t cap_read(uint32_t from, char *dst, size_t max) {
    if (!cap_ready() || from >= CAP_WORDS * 4) return 0;
    size_t n = MIN(max, CAP_WORDS * 4 - from);
    memcpy(dst, (uint8_t *)cap + from, n);
    return n;
}
#endif

// ---- journal : USB + tampon relu par le web ----
#ifndef SIM
#define LOG_SIZE 16384u
static char logb[LOG_SIZE];
static uint32_t log_w;
uint32_t log_total(void) { return log_w; }
size_t log_read(uint32_t *from, char *dst, size_t max) {
    uint32_t f = *from;
    if (f > log_w) f = 0;                                   // le Pico a redemarre
    if (log_w - f > LOG_SIZE) f = log_w - LOG_SIZE;
    size_t n = MIN(max, log_w - f);
    for (size_t i = 0; i < n; i++) dst[i] = logb[(f + i) % LOG_SIZE];
    *from = f + n;
    return n;
}
#endif
void out(const char *fmt, ...) {
    char b[256];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    fputs(b, stdout);
#ifndef SIM
    for (char *p = b; *p; p++) logb[log_w++ % LOG_SIZE] = *p;
#endif
}

// ---- affichage ----
static const char *ctrl_name(uint8_t c) {
    switch (c & 0xF0) {
        case 0x80: return "MCVR vas-y recois";
        case 0x90: return "MCPCH prise en charge";
        case 0xA0: return "MCAMA mise en attente";
        case 0xB0: return "MCVE vas-y emets";
        case 0xC0: return "MCDISC deconnexion";
        case 0xD0: return "MCAPA appel sous attente";
        case 0xE0: return "MCOK/MCUA ok";
        case 0xF0: return "MCAPI appel initial";
        case 0x00: return "consigne/donnees ?";
        default:   return "?";
    }
}

static uint8_t fb[256];
static void show_frame(const ev_t *e) {
    bool tx = e->type == EV_TX;
    uint32_t n = tx ? e->a : e->a - 2, v = MIN(MIN(n, e->len), 32u);
    out("%10lu us  %s%s%s %4lu o", (unsigned long)e->t, tx ? "Pico >" : "     <", e->ok ? "" : " FCS FAUX",
        e->inv ? " DONNEES INVERSEES (permuter A/B)" : "", (unsigned long)n);
    if (n >= 3) out("  %u->%u %02X %s", fb[2], fb[0], fb[1], ctrl_name(fb[1]));
    if (n > 3) {
        out(" :");
        for (uint32_t i = 3; i < v; i++) out(" %02X", fb[i]);
        if (v < n) out(" ...");
    }
    out("\n");
}

#ifndef SIM
// ---- trames pour la page web : les 64 premiers octets de chacune, et les evenements du serveur a leur place ----
typedef struct { uint32_t t; uint16_t n; uint8_t f, k, d[64]; } trame_t;    // f : 1 emise, 2 controle bon, 4 inversee, 8 evenement, 16 poste emule
#define NB_TRAMES 384u
static trame_t trames[NB_TRAMES];
static uint32_t trames_n;
static void trame_note(const ev_t *e) {
    trame_t *r = &trames[trames_n++ % NB_TRAMES];
    if (e->type == EV_SRV) {
        uint8_t s[10] = { e->ok, e->inv, e->a >> 24, e->a >> 16, e->a >> 8, e->a, e->b >> 24, e->b >> 16, e->b >> 8, e->b };
        r->t = e->t * 1000; r->f = 8; r->k = 10 + MIN(e->len, 54u); r->n = r->k;
        memcpy(r->d, s, 10); memcpy(r->d + 10, fb, r->k - 10);
        return;
    }
    if (e->type == EV_EMU) { r->t = e->t; r->n = e->a; r->f = 18 | e->ok; r->k = MIN(e->len, 64u); memcpy(r->d, fb, r->k); return; }
    bool tx = e->type == EV_TX;
    r->t = e->t; r->n = tx ? e->a : e->a - 2; r->f = tx | e->ok << 1 | e->inv << 2; r->k = MIN(r->n, e->len);
    memcpy(r->d, fb, r->k);
}
// En-tete : numero suivant, instant present (us), puis t(4) n(2) f k octets... ; petit-boutiste
size_t trames_read(uint32_t *from, uint8_t *dst, size_t max) {
    uint32_t i = *from, z; size_t l = 8;
    if (i > trames_n) i = 0;
    if (trames_n - i > NB_TRAMES) i = trames_n - NB_TRAMES;
    for (; i < trames_n && l + 72 <= max; i++) { const trame_t *r = &trames[i % NB_TRAMES]; memcpy(dst + l, r, 8 + r->k); l += 8 + r->k; }
    memcpy(dst, &i, 4); z = time_us_32(); memcpy(dst + 4, &z, 4);
    *from = i;
    return l;
}
#endif
// ---- journal lisible pour la page web ----
typedef struct { uint32_t t, a, b; uint8_t type, p; char txt[36]; } suivi_t;
#define NB_SUIVI 160
static suivi_t suivi[NB_SUIVI];
static uint32_t suivi_n;
static void show_srv(const ev_t *e) {
    static const char *N[] = { "appel", "initialisation", "demande", "chargement", "charge", "LANCE", "libere", "reprise", "ECHEC", "refus", "signature inconnue", "message", "listing", "programme envoye", "copie d'ecran", "servi" };
    suivi_t *s = &suivi[suivi_n % NB_SUIVI];
    *s = (suivi_t){ .t = e->t, .a = e->a, .b = e->b, .type = e->ok, .p = e->inv };
    snprintf(s->txt, sizeof s->txt, "%s", (char *)fb);
    suivi_n++;
    out("== poste %u : %s %s (%lu, %lu)\n", e->inv, e->ok < count_of(N) ? N[e->ok] : "?", (char *)fb, (unsigned long)e->a, (unsigned long)e->b);
}
#ifndef SIM
static absolute_time_t t_redem;
static void redemarre(void) { t_redem = make_timeout_time_ms(600); }        // le temps de repondre a la page
#endif
static bool clk_inv(void) { return io_bank0_hw->io[PIN_RXC].ctrl & IO_BANK0_GPIO0_CTRL_INOVER_BITS; }
static void help(void) {
    out("\n=== NanoTete " VERSION " : tete de nanoreseau ===\n");
    out(" t : autotest (cavaliers GP4-GP2 et GP5-GP3, transceivers debranches)\n");
    out(" i : lire et emettre sur l'autre front d'horloge, jusqu'au redemarrage (actuel : %s)\n", clk_inv() ? "inversee" : "normale");
    out(" e : tete de reseau, repond aux postes (actuel : %s)\n v : trames detaillees (actuel : %s)\n", tete_on ? "ACTIVE" : "coupee", verbeux ? "oui" : "non");
#ifndef SIM
    out(" a : armer l'analyseur logique (/brut)   r : l'armer pour le prochain rate\n z : remettre a zero les compteurs de liaison\n");
    out(" b : essai des modules, EMET une trame sur le bus\n d : etat des lignes\n");
    out(" s : reseaux WiFi visibles\n h : aide\n");
    net_status();
#endif
    out("\n");
}
void do_cmd(int k) {
    if (k == 'h') help();
    if (k == 't') want_loop = true;
    if (k == 'b') want_bus = true;
    if (k == 'd') out("LIGNES : donnees=%d horloge=%d, fronts donnees=%lu horloge=%lu\n", gpio_get(PIN_RXD), gpio_get(PIN_RXC),
                      (unsigned long)edges[0], (unsigned long)edges[1]);
#ifndef SIM
    if (k == 'i') { R.horloge = !R.horloge; reg_ligne(); help(); }
    if (k == 'R') { out("redemarrage\n"); redemarre(); }
#endif
    if (k == 'e') { tete_on = !tete_on; help(); }
    if (k == '0' || k == '1') { tete_on = k == '1'; out("tete de reseau %s\n", tete_on ? "ACTIVE" : "coupee"); }
    if (k == 'v') { verbeux = !verbeux; help(); }
#ifndef SIM
    if (k == 's') net_scan();
    if (k == 'a' || k == 'r') {
        cap_auto = false; sleep_us(200);            // le coeur 1 peut etre en train de la rearmer
        cap_arm();
        if (k == 'r' && cap) cap_auto = true;
    }
    if (k == 'z') { for (int i = 0; i < 32; i++) memset((void *)&qual[i], 0, sizeof qual[i]); rx_ok = rx_faux = rx_inv = 0; }
#endif
}
#ifndef SIM
size_t suivi_json(uint32_t n, char *b, size_t max) {
    page_vue = time_us_64() / 1000;
    size_t l = snprintf(b, max, "{\"ms\":%lu,\"postes\":[", (unsigned long)(time_us_64() / 1000));
    bool v = false;
    for (int i = 1; i < 32; i++) {
        volatile poste_t *p = &postes[i];
        if (p->etat == P_ABSENT || l > max - 400) continue;
        char f[13]; for (int k = 0; k < 13; k++) f[k] = p->fichier[k];
        l += snprintf(b + l, max - l, "%s{\"n\":%d,\"etat\":%u,\"ord\":%u,\"fichier\":\"%s\",\"fait\":%lu,\"total\":%lu,\"appels\":%lu,\"reprises\":%lu,\"vu\":%lu,\"emule\":%d}",
                      v ? "," : "", i, p->etat, p->ord, f, (unsigned long)p->fait, (unsigned long)p->total,
                      (unsigned long)p->appels, (unsigned long)p->reprises, (unsigned long)p->vu_ms, v_poste[i]);
        v = true;
    }
    if (n > suivi_n) n = 0;
    if (suivi_n - n > NB_SUIVI) n = suivi_n - NB_SUIVI;
    l += snprintf(b + l, max - l, "],\"evts\":[");
    for (v = false; n < suivi_n && l < max - 160; n++, v = true) {
        suivi_t *s = &suivi[n % NB_SUIVI];
        char t[36]; int k = 0;
        for (char *c = s->txt; *c; c++) if (*c != '"' && *c != '\\' && *c >= 32) t[k++] = *c;
        t[k] = 0;
        l += snprintf(b + l, max - l, "%s[%lu,%u,%u,%lu,%lu,\"%s\"]", v ? "," : "", (unsigned long)s->t, s->p, s->type,
                      (unsigned long)s->a, (unsigned long)s->b, t);
    }
    return l + snprintf(b + l, max - l, "],\"n\":%lu}", (unsigned long)n);
}
size_t liaison_json(char *b, size_t max) {                 // analyseur : 0 vide, 1 arme, 2 pret, 3 attend un rate
    size_t l = snprintf(b, max, "{\"ms\":%lu,\"verbeux\":%s,\"analyseur\":%d,\"ok\":%lu,\"faux\":%lu,\"inv\":%lu,\"perdus\":%lu,\"postes\":[",
                        (unsigned long)(time_us_64() / 1000), verbeux ? "true" : "false", cap_auto ? 3 : cap_ready() ? 2 : cap_armed,
                        (unsigned long)rx_ok, (unsigned long)rx_faux, (unsigned long)rx_inv, (unsigned long)q_lost);
    bool v = false;
    for (int i = 1; i < 32 && l < max - 320; i++) {
        qual_t q; memcpy(&q, (const void *)&qual[i], sizeof q);
        if (!q.essais && !q.sans && !postes[i].appels) continue;
        l += snprintf(b + l, max - l, "%s{\"n\":%d,\"ord\":%u,\"appels\":%lu,\"essais\":%lu,\"echo\":%lu,\"acquit\":%lu,\"lecture\":%lu,\"fin\":%lu,\"prises\":%lu,\"sans\":%lu,"
                      "\"emis\":%lu,\"recus\":%lu,\"delai\":[%u,%lu,%u],\"lecho\":[%u,%u]}", v ? "," : "", i, postes[i].ord, (unsigned long)postes[i].appels,
                      (unsigned long)q.essais, (unsigned long)q.echo, (unsigned long)q.acquit, (unsigned long)q.lecture, (unsigned long)q.fin, (unsigned long)q.prises, (unsigned long)q.sans,
                      (unsigned long)q.emis, (unsigned long)q.recus, q.d_min, (unsigned long)(q.d_nb ? q.d_som / q.d_nb : 0), q.d_max, q.e_min, q.e_max);
        v = true;
    }
    return l + snprintf(b + l, max - l, "]}");
}
bool tete_active(void) { return tete_on; }
size_t tableau_json(char *b, size_t max) {                  // messagerie : une ligne par poste
    size_t l = snprintf(b, max, "[");
    for (int i = 0; i < 32; i++) {
        if (i && f_com[i][0] == 0xFF) continue;
        char t[31]; int n = 0;
        for (; n < 30 && f_com[i][2 + n] >= 32 && f_com[i][2 + n] < 127; n++) t[n] = f_com[i][2 + n] == '"' || f_com[i][2 + n] == '\\' ? '\'' : f_com[i][2 + n];
        while (n && t[n - 1] == ' ') n--;
        t[n] = 0;
        l += snprintf(b + l, max - l, "%s[%d,\"%s\"]", l > 1 ? "," : "", i, t);
    }
    return l + snprintf(b + l, max - l, "]");
}
void safe_stop(void) {
    w_arret = true;
    multicore_reset_core1();
    gpio_put(PIN_DE, 0);
}
void state_json(char *b, size_t n) {
    int32_t rssi = 0;
    cyw43_wifi_get_rssi(&cyw43_state, &rssi);
    uint8_t h[7]; hal_heure(h);
    snprintf(b, n, "{\"version\":\"" VERSION "\",\"duree_s\":%lu,\"rssi\":%ld,\"tete\":%s,\"horloge_inversee\":%s,\"evenements_perdus\":%lu,\"journal\":%lu,\"capture\":%s,\"disques\":%s,\"heure\":\"%02u/%02u/%02u %02u:%02u:%02u\",\"heure_sure\":%s,\"essai\":%s,\"echecs\":%d,\"emplacement\":\"%c\",\"integre\":%s,\"temoins\":%lu,\"nom\":\"%s\"}",
             (unsigned long)(time_us_64() / 1000000), (long)rssi, tete_on ? "true" : "false", clk_inv() ? "true" : "false",
             (unsigned long)q_lost, (unsigned long)log_w, cap_ready() ? "true" : "false", fs_ok ? "true" : "false", h[0], h[1], h[2], h[3], h[4], h[5], h_base ? "true" : "false", gardien_essai() ? "true" : "false", gardien_echecs(), 'A' + gardien_case(), NB_FICHIERS ? "true" : "false", (unsigned long)(sio_hw->gpio_out >> PIN_LRX & 7), R.nom);
}
#endif

static void ui_poll(void) {
    static bool was;
    static uint32_t lost;
#ifdef SIM
    bool con = true;
#else
    bool con = stdio_usb_connected();
#endif
    if (con && !was) help();
    was = con;

    int k = getchar_timeout_us(0);
#ifndef SIM
    if (k >= 0 && !net_config_char(k)) do_cmd(k);
#else
    if (k >= 0) do_cmd(k);
#endif

    for (uint i = 0; i < 2; i++) {
        uint pin = i ? PIN_RXC : PIN_RXD;
        uint32_t m = (GPIO_IRQ_EDGE_FALL | GPIO_IRQ_EDGE_RISE) << (4 * (pin % 8));
        if (io_bank0_hw->intr[pin / 8] & m) { io_bank0_hw->intr[pin / 8] = m; edges[i]++; }
    }

    if (q_r == q_w) return;
    __dmb();
    ev_t e;
    q_read(q_r, &e, sizeof e);
    if (e.len) q_read(q_r + sizeof e, fb, MIN(e.len, sizeof fb));
    __dmb();
    q_r = q_r + sizeof e + e.len;

    switch (e.type) {
        case EV_TX:
#ifndef SIM
        case EV_FRAME:   trame_note(&e); show_frame(&e); break;
        case EV_SRV:     trame_note(&e); show_srv(&e); break;
        case EV_EMU:     trame_note(&e); break;
#else
        case EV_FRAME:   show_frame(&e); break;
        case EV_SRV:     show_srv(&e); break;
#endif
        case EV_LOOP:    out("%10lu us  >>> %s doit suivre\n", (unsigned long)e.t,
                             e.ok ? "essai du bus : une trame de 20 octets" : "autotest : une trame de 63 octets"); break;
        case EV_OVERRUN: out("!!! debordement\n"); break;
    }
    if (q_lost != lost) { lost = q_lost; out("!!! %lu evenements perdus\n", (unsigned long)lost); }
}

int main(void) {
    gpio_init(PIN_DE); gpio_put(PIN_DE, 0); gpio_set_dir(PIN_DE, GPIO_OUT);    // jamais d'emission au demarrage
#ifndef SIM
    qmi_hw->atrans[1] = 0x400u << 16;               // 0x10400000 : la flash entiere
    __dsb();
#endif
    stdio_init_all();

    // Reception
    uint off = pio_add_program(pio0, &nr_rx_program);
    sm_rx = pio_claim_unused_sm(pio0, true);
    pio_sm_config c = nr_rx_program_get_default_config(off);
    pio_gpio_init(pio0, PIN_RXD); pio_gpio_init(pio0, PIN_RXC);
    gpio_pull_up(PIN_RXD); gpio_pull_up(PIN_RXC);   // pas de pull-down : erratum RP2350-E9
    sm_config_set_in_pins(&c, PIN_RXD);
    sm_config_set_in_shift(&c, false, true, 1);
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_RX);
    pio_sm_set_consecutive_pindirs(pio0, sm_rx, PIN_RXD, 2, false);
    pio_sm_init(pio0, sm_rx, off, &c);

    rx_dma = dma_claim_unused_channel(true);
    dma_channel_config d = dma_channel_get_default_config(rx_dma);
    channel_config_set_transfer_data_size(&d, DMA_SIZE_8);
    channel_config_set_read_increment(&d, false);
    channel_config_set_write_increment(&d, true);
    channel_config_set_ring(&d, true, RING_BITS);
    channel_config_set_dreq(&d, pio_get_dreq(pio0, sm_rx, false));
    dma_channel_configure(rx_dma, &d, ring, &pio0->rxf[sm_rx], RX_COUNT, true);

    // Emission
    off = pio_add_program(pio1, &nr_tx_program);
    sm_tx = pio_claim_unused_sm(pio1, true);
    c = nr_tx_program_get_default_config(off);
    pio_gpio_init(pio1, PIN_TXD); pio_gpio_init(pio1, PIN_TXC);
    sm_config_set_out_pins(&c, PIN_TXD, 1);
    sm_config_set_sideset_pins(&c, PIN_TXC);
    sm_config_set_out_shift(&c, true, true, 8);
    sm_config_set_clkdiv(&c, (float)clock_get_hz(clk_sys) / (BITRATE * 4));
    pio_sm_set_consecutive_pindirs(pio1, sm_tx, PIN_TXD, 2, true);
    pio_sm_init(pio1, sm_tx, off, &c);
#ifndef SIM
    reg_charge();
    reg_ligne();
#endif
    pio_sm_set_enabled(pio1, sm_tx, true);
    pio_sm_set_enabled(pio0, sm_rx, true);

#ifdef SIM         // simulateur a un seul coeur : on joue l'autotest puis un appel initial
    #include "test/sim.inc"
#endif
#ifndef SIM
    flash_safe_execute_core_init();                 // le coeur 1 peut nous suspendre pour ecrire en flash
#endif
    static uint32_t pile1[4096];                    // littlefs et les fichiers indexes demandent plus que les 2 Ko habituels
    v_note = emu_note;
    multicore_launch_core1_with_stack(core1_main, pile1, sizeof pile1);

#ifdef SIM
    while (true) ui_poll();
#else
    for (uint i = PIN_LRX; i <= PIN_LOK; i++) { gpio_init(i); gpio_set_dir(i, GPIO_OUT); }
    gpio_put(PIN_LOK, 1);
    net_init();
    watchdog_enable(8000, true);
    while (true) {
        watchdog_update(); net_poll(); ui_poll(); leds();
        if (!is_nil_time(t_redem) && time_reached(t_redem)) { safe_stop(); watchdog_reboot(0, 0, 10); while (true) tight_loop_contents(); }
    }
#endif
}
