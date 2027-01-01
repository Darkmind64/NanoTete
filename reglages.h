// Reglages modifiables depuis la page web, gardes en flash. Ceux de la ligne sont lus a chaque trame : ils restent en RAM.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#define REG_MAGIC 0x4E525032u
#define REG_NOM 16
typedef struct {
    uint32_t magic;
    // ligne
    uint16_t horloge;               // 1 : lit et emet sur l'autre front d'horloge
    uint16_t debit;                 // kbit/s, notre emission
    uint16_t silence;               // us sans horloge avant un ordre
    uint16_t trame;                 // us entre l'echo et la trame longue, premier essai
    uint16_t echo;                  // us avant notre echo, premier essai
    uint16_t fanions;               // avant chaque trame ; doubles aux essais pairs
    uint16_t essais, pause;         // par ordre ; us entre deux essais
    uint16_t att_echo, att_acquit;  // us
    uint16_t bloc;                  // octets par bloc
    // general
    uint16_t tete, trames, presence, voyant, ntp, ete;
    int16_t fuseau;                 // quarts d'heure
    uint16_t sauve, copies;         // sauvegarde tous les n jours, 0 : jamais ; nombre de jeux gardes
    uint16_t ext, i2c;              // extension : 0 aucune, 1 carte SD, 2 memoire I2C ; Ko par adresse I2C
    char nom[REG_NOM];
    uint32_t crc;
} reglages_t;
typedef struct { const char *nom; uint16_t ou; int16_t def, min, max; } reg_desc_t;
#define REG(n, d, a, b) { #n, offsetof(reglages_t, n), d, a, b }
static const reg_desc_t REGS[] = {
    REG(horloge, 1, 0, 1), REG(debit, 500, 250, 500), REG(silence, 250, 20, 1000), REG(trame, 80, 10, 400), REG(echo, 100, 30, 400), REG(fanions, 10, 2, 16),
    REG(essais, 6, 1, 12), REG(pause, 4000, 500, 30000), REG(att_echo, 6000, 1000, 30000), REG(att_acquit, 12000, 3000, 30000), REG(bloc, 1024, 128, 1024),
    REG(tete, 1, 0, 1), REG(trames, 1, 0, 1), REG(presence, 1, 0, 1), REG(voyant, 1, 0, 1), REG(ntp, 1, 0, 1), REG(ete, 1, 0, 1),
    REG(fuseau, 4, -48, 56), REG(sauve, 0, 0, 31), REG(copies, 5, 1, 30), REG(ext, 0, 0, 2), REG(i2c, 64, 32, 64) };
#define NB_REGS (sizeof REGS / sizeof *REGS)
#ifndef RAPIDE_D
#define RAPIDE_D
#endif
RAPIDE_D static reglages_t R = { .horloge = 1, .debit = 500, .silence = 250, .trame = 80, .echo = 100, .fanions = 10, .essais = 6, .pause = 4000, .att_echo = 6000, .att_acquit = 12000, .bloc = 1024,
                                 .tete = 1, .trames = 1, .presence = 1, .voyant = 1, .ntp = 1, .ete = 1, .fuseau = 4, .sauve = 0, .copies = 5, .ext = 0, .i2c = 64, .nom = "nanotete" };
static void reg_defauts(reglages_t *r) {
    memset(r, 0, sizeof *r);
    for (unsigned i = 0; i < NB_REGS; i++) { int16_t v = REGS[i].def; memcpy((char *)r + REGS[i].ou, &v, 2); }
    strcpy(r->nom, "nanotete");
}
static int reg_lit(const reglages_t *r, unsigned i) { int16_t v; memcpy(&v, (const char *)r + REGS[i].ou, 2); return v; }
static bool reg_nom_ok(const char *n) {             // un nom de machine : a-z 0-9 -
    size_t l = strlen(n);
    if (!l || l >= REG_NOM || n[0] == '-' || n[l - 1] == '-') return false;
    for (; *n; n++) if (!((*n >= 'a' && *n <= 'z') || (*n >= '0' && *n <= '9') || *n == '-')) return false;
    return true;
}
static bool reg_pose(reglages_t *r, const char *nom, const char *v) {       // faux : inconnu ou hors bornes, rien n'est change
    if (!strcmp(nom, "nom")) { if (!reg_nom_ok(v)) return false; memset(r->nom, 0, REG_NOM); strcpy(r->nom, v); return true; }
    for (unsigned i = 0; i < NB_REGS; i++) {
        if (strcmp(nom, REGS[i].nom)) continue;
        char *f; long x = strtol(v, &f, 10);
        if (f == v || *f || x < REGS[i].min || x > REGS[i].max) return false;
        if (!strcmp(nom, "i2c") && x != 32 && x != 64) return false;
        int16_t w = x; memcpy((char *)r + REGS[i].ou, &w, 2);
        return true;
    }
    return false;
}
static bool reg_valide(const reglages_t *r) {       // relu de la flash : chaque valeur doit tenir dans ses bornes
    for (unsigned i = 0; i < NB_REGS; i++) { int v = reg_lit(r, i); if (v < REGS[i].min || v > REGS[i].max) return false; }
    return r->magic == REG_MAGIC && !r->nom[REG_NOM - 1] && reg_nom_ok(r->nom);
}
static size_t reg_json(const reglages_t *r, char *b, size_t max) {          // nom : [valeur, defaut, minimum, maximum]
    size_t l = snprintf(b, max, "{\"nom\":[\"%s\",\"nanotete\"]", r->nom);
    for (unsigned i = 0; i < NB_REGS && l < max; i++) l += snprintf(b + l, max - l, ",\"%s\":[%d,%d,%d,%d]", REGS[i].nom, reg_lit(r, i), REGS[i].def, REGS[i].min, REGS[i].max);
    return l + snprintf(b + l, max - l, "}");
}
