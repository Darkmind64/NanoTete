// Stockage supplementaire : carte SD (SPI) ou memoires I2C 24Cxx / FRAM, vu comme un second littlefs.
// Pas de materiel ici : ext_spi, ext_cs, ext_vitesse et ext_i2c_* sont fournis par main.c ou par le modele du test.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "lfs/lfs.h"
static uint8_t ext_spi(uint8_t v);                                  // echange un octet
static void ext_cs(bool actif);
static void ext_vitesse(bool rapide);                               // 400 kHz, puis 10 MHz
static bool ext_i2c_lit(uint8_t a, uint16_t o, uint8_t *b, size_t n);
static bool ext_i2c_ecrit(uint8_t a, uint16_t o, const uint8_t *b, size_t n);  // 64 octets au plus, dans une page
static uint32_t ext_ms(void);

// ---- carte SD ----
#define SD_MAX_BLOCS 32768u                                         // 128 Mo suffisent ; au-dela, chercher la place libre serait long
static bool sd_hc; static uint32_t sd_secteurs;
static bool sd_attend(uint8_t v, uint32_t ms) { uint32_t t = ext_ms(); do { if (ext_spi(0xFF) == v) return true; } while (ext_ms() - t < ms); return false; }
static uint8_t sd_cmd(uint8_t c, uint32_t a) {
    ext_cs(false); ext_spi(0xFF); ext_cs(true); ext_spi(0xFF);
    if (c && !sd_attend(0xFF, 300)) return 0xFF;
    ext_spi(0x40 | c); ext_spi(a >> 24); ext_spi(a >> 16); ext_spi(a >> 8); ext_spi(a);
    ext_spi(c == 0 ? 0x95 : c == 8 ? 0x87 : 1);                     // seuls CRC exiges en mode SPI
    uint8_t r = 0xFF; for (int i = 0; i < 10 && (r & 0x80); i++) r = ext_spi(0xFF);
    return r;
}
static void sd_fin(void) { ext_cs(false); ext_spi(0xFF); }
static bool sd_bloc(uint8_t *b, size_t n) {
    uint32_t t = ext_ms(); uint8_t v;
    while ((v = ext_spi(0xFF)) == 0xFF) if (ext_ms() - t > 300) return false;
    if (v != 0xFE) return false;
    for (size_t i = 0; i < n; i++) b[i] = ext_spi(0xFF);
    ext_spi(0xFF); ext_spi(0xFF);
    return true;
}
static bool sd_debut(void) {
    uint8_t r[16]; bool v2 = false; uint32_t t;
    sd_secteurs = 0;
    ext_vitesse(false); ext_cs(false);
    for (int i = 0; i < 12; i++) ext_spi(0xFF);
    int k = 0; while (sd_cmd(0, 0) != 1) if (++k > 10) { sd_fin(); return false; }
    if (sd_cmd(8, 0x1AA) == 1) { for (int i = 0; i < 4; i++) r[i] = ext_spi(0xFF); v2 = r[2] == 1 && r[3] == 0xAA; }
    t = ext_ms();
    do { sd_cmd(55, 0); r[0] = sd_cmd(41, v2 ? 0x40000000 : 0); if (ext_ms() - t > 1200) { sd_fin(); return false; } } while (r[0]);
    sd_hc = false;
    if (v2 && !sd_cmd(58, 0)) { for (int i = 0; i < 4; i++) r[i] = ext_spi(0xFF); sd_hc = r[0] & 0x40; }
    if (!sd_hc && sd_cmd(16, 512)) { sd_fin(); return false; }
    bool ok = !sd_cmd(9, 0) && sd_bloc(r, 16);                      // CSD : capacite
    sd_fin();
    if (!ok) return false;
    if (r[0] >> 6) sd_secteurs = ((uint32_t)(r[7] & 63) << 16 | r[8] << 8 | r[9]) * 1024 + 1024;
    else sd_secteurs = ((uint32_t)((r[6] & 3) << 10 | r[7] << 2 | r[8] >> 6) + 1) << (((r[9] & 3) << 1 | r[10] >> 7) + 2 + (r[5] & 15) - 9);
    ext_vitesse(true);
    return sd_secteurs >= 2048;
}
static bool sd_lit1(uint32_t s, uint8_t *b) { bool ok = !sd_cmd(17, sd_hc ? s : s * 512) && sd_bloc(b, 512); sd_fin(); return ok; }
static bool sd_ecrit1(uint32_t s, const uint8_t *b) {
    bool ok = !sd_cmd(24, sd_hc ? s : s * 512);
    if (ok) {
        ext_spi(0xFF); ext_spi(0xFE);
        for (int i = 0; i < 512; i++) ext_spi(b[i]);
        ext_spi(0xFF); ext_spi(0xFF);
        ok = (ext_spi(0xFF) & 31) == 5 && sd_attend(0xFF, 600);
        if (ok) ok = !sd_cmd(13, 0) && !ext_spi(0xFF);              // etat : l'ecriture a-t-elle vraiment reussi ?
    }
    sd_fin();
    return ok;
}
static int sd_r(const struct lfs_config *c, lfs_block_t b, lfs_off_t o, void *d, lfs_size_t n) {
    for (lfs_size_t i = 0; i < n; i += 512) { uint32_t s = b * 8 + (o + i) / 512; if (!sd_lit1(s, (uint8_t *)d + i) && !sd_lit1(s, (uint8_t *)d + i)) return LFS_ERR_IO; }
    (void)c; return 0;
}
static int sd_p(const struct lfs_config *c, lfs_block_t b, lfs_off_t o, const void *d, lfs_size_t n) {
    for (lfs_size_t i = 0; i < n; i += 512) { uint32_t s = b * 8 + (o + i) / 512; if (!sd_ecrit1(s, (const uint8_t *)d + i) && !sd_ecrit1(s, (const uint8_t *)d + i)) return LFS_ERR_IO; }
    (void)c; return 0;
}
// ---- memoires I2C : chaque adresse qui repond, de 50 a 57, apporte 32 ou 64 Ko ; elles sont mises bout a bout ----
static uint32_t i2c_pas = 65536; static uint8_t i2c_nb, i2c_prem;
static bool i2c_debut(uint32_t ko) {
    uint8_t v; i2c_pas = ko * 1024; i2c_nb = 0;
    for (uint8_t a = 0x50; a < 0x58; a++) { if (ext_i2c_lit(a, 0, &v, 1)) { if (!i2c_nb++) i2c_prem = a; } else if (i2c_nb) break; }
    return i2c_nb;
}
static int i2c_r(const struct lfs_config *c, lfs_block_t b, lfs_off_t o, void *d, lfs_size_t n) {
    uint32_t p = b * c->block_size + o; uint8_t *q = d;
    while (n) { uint32_t k = i2c_pas - p % i2c_pas; if (k > n) k = n; if (k > 256) k = 256; if (!ext_i2c_lit(i2c_prem + p / i2c_pas, p % i2c_pas, q, k)) return LFS_ERR_IO; p += k; q += k; n -= k; }
    return 0;
}
static int i2c_p(const struct lfs_config *c, lfs_block_t b, lfs_off_t o, const void *d, lfs_size_t n) {
    uint32_t p = b * c->block_size + o; const uint8_t *q = d;
    for (; n; p += 64, q += 64, n -= 64) if (!ext_i2c_ecrit(i2c_prem + p / i2c_pas, p % i2c_pas, q, 64)) return LFS_ERR_IO;
    return 0;
}
static int ext_rien(const struct lfs_config *c) { (void)c; return 0; }
static int ext_efface(const struct lfs_config *c, lfs_block_t b) { (void)c; (void)b; return 0; }     // ces memoires se reecrivent sans effacement

static uint8_t ext_rb[512], ext_pb[512], ext_lb[128] __attribute__((aligned(4)));
static struct lfs_config ext_cfg = { .erase = ext_efface, .sync = ext_rien, .read_buffer = ext_rb, .prog_buffer = ext_pb, .lookahead_buffer = ext_lb, .cache_size = 512, .lookahead_size = 128, .block_cycles = -1 };
static uint32_t ext_blocs;
static bool ext_detecte(int type, uint32_t ko) {
    if (type == 1) {
        if (!sd_debut()) return false;
        ext_cfg.read = sd_r; ext_cfg.prog = sd_p; ext_cfg.read_size = ext_cfg.prog_size = 512; ext_cfg.block_size = 4096;
        ext_blocs = sd_secteurs / 8 < SD_MAX_BLOCS ? sd_secteurs / 8 : SD_MAX_BLOCS;
        return true;
    }
    if (type == 2) {
        if (!i2c_debut(ko)) return false;
        ext_cfg.read = i2c_r; ext_cfg.prog = i2c_p; ext_cfg.read_size = 1; ext_cfg.prog_size = 64; ext_cfg.block_size = 1024;
        ext_blocs = i2c_nb * i2c_pas / 1024;
        return true;
    }
    return false;
}
