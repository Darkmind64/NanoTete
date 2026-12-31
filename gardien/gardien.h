// Choix du firmware au demarrage : deux emplacements, essai d'une mise a jour, retour a l'ancien si elle ne se confirme pas.
// 0-16 Ko : gardien. 16-640 Ko : emplacement A. 640-1264 Ko : emplacement B. 0x3F1000 et 0x3F2000 : journal d'etat.
// Aucune dependance materielle : g_lit, g_efface et g_prog sont fournis par l'appelant (gardien, firmware ou test).
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#define G_TAILLE  0x4000u
#define G_SIGNE   "NANOTETE-GARDIEN"        // 16 derniers octets du gardien
#define G_PLACE   0x9C000u
#define G_JOURNAL 0x3F1000u
#define G_MAGIQUE 0x47415244u
#define G_ESSAIS  3
static const uint32_t G_OFF[2] = { 0x4000u, 0xA0000u };
typedef struct { uint32_t magique, seq; uint8_t actif, essai, tentatives, echecs; uint32_t len, crc, somme; } g_etat_t;   // essai : 0xFF, aucun

static const uint8_t *g_lit(uint32_t off);
static void g_efface(uint32_t off);                         // un secteur de 4 Ko
static void g_prog(uint32_t off, const uint8_t *page);      // une page de 256 octets

static uint32_t g_crc(const uint8_t *d, uint32_t n, uint32_t c) {      // c : 0, ou le resultat precedent
    static uint32_t t[16];
    if (!t[1]) for (uint32_t i = 0; i < 16; i++) { uint32_t v = i; for (int k = 0; k < 4; k++) v = (v >> 1) ^ (0xEDB88320u & -(v & 1)); t[i] = v; }
    for (c = ~c; n--; ) { c ^= *d++; c = (c >> 4) ^ t[c & 15]; c = (c >> 4) ^ t[c & 15]; }
    return ~c;
}
static bool g_bon(const g_etat_t *e) { return e->magique == G_MAGIQUE && e->somme == g_crc((const uint8_t *)e, sizeof *e - 4, 0) && e->actif < 2; }
static int g_cherche(g_etat_t *e) {                         // page du dernier etat valide (0 a 31), -1 si aucun
    int p = -1;
    *e = (g_etat_t){ .magique = G_MAGIQUE, .essai = 0xFF };
    for (int i = 0; i < 32; i++) {
        g_etat_t x; memcpy(&x, g_lit(G_JOURNAL + i * 256), sizeof x);
        if (g_bon(&x) && (p < 0 || (int32_t)(x.seq - e->seq) > 0)) { *e = x; p = i; }
    }
    return p;
}
static bool g_vierge(int p) { const uint8_t *d = g_lit(G_JOURNAL + p * 256); for (int i = 0; i < 256; i++) if (d[i] != 0xFF) return false; return true; }
static void g_note(g_etat_t *e) {                           // ajoute un etat ; le precedent reste lisible jusqu'au bout
    g_etat_t vieux; int p = g_cherche(&vieux), n = -1;
    uint8_t page[256];
    int s = p < 0 ? 0 : p / 16;
    for (int i = p + 1; i < (s + 1) * 16; i++) if (g_vierge(i)) { n = i; break; }
    if (n < 0) { n = p < 0 ? 0 : (s ^ 1) * 16; g_efface(G_JOURNAL + n * 256); }
    e->magique = G_MAGIQUE; e->seq = vieux.seq + 1; e->somme = g_crc((const uint8_t *)e, sizeof *e - 4, 0);
    memset(page, 0xFF, sizeof page); memcpy(page, e, sizeof *e);
    g_prog(G_JOURNAL + n * 256, page);
}
static bool g_lancable(int k) { uint32_t v[2]; memcpy(v, g_lit(G_OFF[k]), 8); return (v[0] >> 20) == 0x200 && (v[1] & 1) && v[1] >= 0x10000000u && v[1] < 0x10000000u + G_PLACE; }
static int g_choisit(void) {                                // emplacement a lancer, -1 si aucun
    g_etat_t e; g_cherche(&e);
    if (e.essai < 2) {
        if (e.tentatives < G_ESSAIS && e.len <= G_PLACE && g_lancable(e.essai) && g_crc(g_lit(G_OFF[e.essai]), e.len, 0) == e.crc) {
            e.tentatives++; g_note(&e);
            return e.essai;
        }
        e.essai = 0xFF; if (e.echecs < 255) e.echecs++;
        g_note(&e);
    }
    return g_lancable(e.actif) ? e.actif : g_lancable(e.actif ^ 1) ? e.actif ^ 1 : -1;
}
static void g_propose(int k, uint32_t len, uint32_t crc) {  // le firmware vient d'ecrire l'emplacement k
    g_etat_t e; g_cherche(&e);
    e.actif = k ^ 1; e.essai = k; e.tentatives = 0; e.len = len; e.crc = crc;
    g_note(&e);
}
static void g_confirme(int k) {                             // l'emplacement k fonctionne
    g_etat_t e; g_cherche(&e);
    if (e.essai != k) return;
    e.actif = k; e.essai = 0xFF; e.tentatives = 0; e.echecs = 0;
    g_note(&e);
}
