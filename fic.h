// Disques et fichiers de la tete de reseau (littlefs). Independant du materiel : le test et l'emulateur l'utilisent tel quel.
// Un disque = un repertoire. Un fichier = en-tete reseau de 128 octets + donnees, comme sur les disquettes d'origine.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "lfs/lfs.h"

enum { E_DISQUE = 128, E_SYNTAXE, E_IDENT, E_IDENT_PRISE = 132, E_FINCAT, E_ABSENT, E_AMBIGU, E_MAUVAISE_ID = 137, E_RESERVE, E_DEJA_ECR,
       E_TABLE_NL, E_TABLE_FI, E_EXISTE, E_SANS_ENTETE, E_LECTURE_SEULE, E_DEJA_LEC, E_ECR_AUTRE, E_NL, E_FIN = 149, E_OUVERT = 151,
       E_NON_INDEXE = 153, E_FONCTION, E_DISQUE_ERR, E_BUFFER = 157, E_LONGUEUR = 160, E_PLEIN, E_PARAM, E_FINSPOOL, E_ABS_SPOOL,
       E_BINAIRE = 166, E_ENR_ABSENT = 181, E_ENR_RESERVE, E_ENR_PLEIN, E_TABLE_RES, E_ENR_OFFSET, E_PARTIEL };

#define NB_DISQUES 10
#define NOM_DISQUE 17               // 16 caracteres + 0
#define TETE 128
#define F_MIN(a, b) ((uint32_t)(a) < (uint32_t)(b) ? (uint32_t)(a) : (uint32_t)(b))
#define NB_OUVERTS 10
#define NB_RESERVES 12

void hal_heure(uint8_t h[7]);       // jour, mois, annee (0-99), heure, minute, seconde, dixieme

static lfs_t fs, fs2;                // memoire du Pico, extension (facultative)
static bool fs_ok;
// Chaque disque (premier element du chemin) vit sur l'un des deux. Un fichier ouvert garde le sien dans cfg->attrs, inutilise sinon.
enum { X_ABSENT, X_VIERGE, X_PRET };
#define NB_EXT 48
static uint8_t f_ext;                // etat de l'extension
static char f_extd[NB_EXT][17]; static uint8_t f_nextd, f_masques;
static lfs_t *f_vol(const char *ch) {
    size_t l = strcspn(ch, "/");
    for (int i = 0; i < f_nextd; i++) if (strlen(f_extd[i]) == l && !memcmp(f_extd[i], ch, l)) return &fs2;
    return &fs;
}
#define V_DE(f) ((f)->cfg->attrs ? &fs2 : &fs)
#ifndef FS_BLOCS
#define FS_BLOCS 688                // 2,7 Mo ; les disques plus petits des versions anterieures sont agrandis au demarrage
#endif
static char f_mont[NB_DISQUES][NOM_DISQUE];
static uint8_t f_ident[32][8], f_com[32][32];
static bool f_temp[32];
static uint16_t f_cat[32];
static struct { uint8_t poste; uint16_t enr; char ch[40]; } f_res[NB_RESERVES];
typedef struct {
    uint8_t used, poste, ecr, type, mode, sale, entete;
    uint32_t len;
    char ch[40];
    lfs_file_t f; struct lfs_file_config c; uint8_t b[512];
} ouvert_t;
static ouvert_t f_ouv[NB_OUVERTS];
static uint8_t f_tmpb[512], f_tmpb2[512];

static int f_openv(lfs_file_t *f, const char *ch, int fl, struct lfs_file_config *c) { lfs_t *v = f_vol(ch); c->attrs = v == &fs2 ? (struct lfs_attr *)&fs2 : NULL; return lfs_file_opencfg(v, f, ch, fl, c); }
// deux configurations par tampon : changer celle d'un fichier encore ouvert sur l'autre volume l'egarerait
static int f_open1(lfs_file_t *f, const char *ch, int fl) { static struct lfs_file_config c[2] = { { .buffer = f_tmpb }, { .buffer = f_tmpb } }; return f_openv(f, ch, fl, &c[f_vol(ch) == &fs2]); }
static int f_open2(lfs_file_t *f, const char *ch, int fl) { static struct lfs_file_config c[2] = { { .buffer = f_tmpb2 }, { .buffer = f_tmpb2 } }; return f_openv(f, ch, fl, &c[f_vol(ch) == &fs2]); }

// ---- noms ----
static bool f_car(uint8_t c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c && strchr("$_-!#%&'()@^{}~", c)); }
static int f_nom(const uint8_t *n, char *o) {               // 8+3 -> NOM.EXT
    int k = 0; bool fini = false;
    for (int i = 0; i < 11; i++) {
        uint8_t c = n[i];
        if (i == 8) { if (!k) return E_SYNTAXE; o[k++] = '.'; fini = false; }
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c == '?' || c == '*') return E_AMBIGU;
        if (c == ' ' || !c) { fini = true; continue; }
        if (fini || !f_car(c)) return E_SYNTAXE;
        o[k++] = c;
    }
    if (o[k - 1] == '.') k--;
    o[k] = 0;
    return 0;
}
static void f_eclate(const char *nom, uint8_t *n) {         // NOM.EXT -> 8+3
    memset(n, ' ', 11);
    const char *p = strrchr(nom, '.');
    int l = p ? p - nom : (int)strlen(nom);
    memcpy(n, nom, l > 8 ? 8 : l);
    if (p) for (int i = 0; i < 3 && p[1 + i]; i++) n[8 + i] = p[1 + i];
}
static int f_chemin(uint8_t d, const uint8_t *n, char *o) {
    if (!d || d > NB_DISQUES || !f_mont[d - 1][0]) return E_DISQUE;
    int k = sprintf(o, "%s/", f_mont[d - 1]);
    return f_nom(n, o + k);
}
static int f_err(int e) { return e >= 0 ? 0 : e == LFS_ERR_NOENT ? E_ABSENT : e == LFS_ERR_NOSPC ? E_PLEIN : e == LFS_ERR_EXIST ? E_EXISTE : E_DISQUE_ERR; }

// ---- en-tete ----
static bool f_est_nr(const uint8_t *h) { return !memcmp(h, "*NRUSTL*", 8); }
static void f_dates(uint8_t *h, bool crea) {
    uint8_t t[7]; hal_heure(t);
    if (crea) { h[26] = t[2]; h[27] = t[1]; h[28] = t[0]; }
    h[29] = t[2]; h[30] = t[1]; h[31] = t[0];
}
static void f_entete(uint8_t *h, const uint8_t *id, uint8_t type, uint8_t mode, uint8_t ord, uint8_t appl, uint32_t len) {
    memset(h, 0, TETE);
    memcpy(h, "*NRUSTL*", 8);
    if (id) memcpy(h + 8, id, 8); else memset(h + 8, ' ', 8);
    h[16] = 1; h[17] = type; h[18] = mode;
    len += TETE; h[19] = len; h[20] = len >> 8; h[21] = len >> 16;
    h[24] = h[25] = 3; h[32] = ord; h[33] = appl;
    f_dates(h, true);
}
static uint32_t f_long(const uint8_t *h, uint32_t taille) {     // longueur utile annoncee, bornee par la taille reelle
    uint32_t l = h[19] | h[20] << 8 | h[21] << 16;
    return (l >= TETE && l <= taille ? l : taille) - TETE;
}
static int f_lire_tete(const char *ch, uint8_t *h, uint32_t *taille) {
    lfs_file_t f; int e = f_open1(&f, ch, LFS_O_RDONLY);
    if (e < 0) return f_err(e);
    memset(h, 0, TETE);
    lfs_file_read(V_DE(&f), &f, h, TETE);
    if (taille) *taille = lfs_file_size(V_DE(&f), &f);
    lfs_file_close(V_DE(&f), &f);
    return 0;
}

// ---- disques montes ----
static void f_montage_ecrire(void) {
    lfs_file_t f;
    if (f_open1(&f, ".montage", LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC) < 0) return;
    lfs_file_write(V_DE(&f), &f, f_mont, sizeof f_mont);
    lfs_file_close(V_DE(&f), &f);
}
static void f_formate(const struct lfs_config *c) { struct lfs_config k = *c; k.block_count = FS_BLOCS; lfs_format(&fs, &k); }
// Des disquettes presentes mais illisibles ne sont jamais effacees sans qu'on le demande.
static bool f_monte(const struct lfs_config *c) {
    uint8_t m[8];
    for (int k = 0; k < 3; k++) if (lfs_mount(&fs, c) >= 0) return true;
    for (int b = 0; b < 2; b++) if (!c->read(c, b, 8, m, 8) && !memcmp(m, "littlefs", 8)) return false;
    f_formate(c);
    return lfs_mount(&fs, c) >= 0;
}
#ifndef X_ATTENDU
#define X_ATTENDU 0                 // extension demandee : un disque introuvable est peut-etre sur une carte retiree
#endif
// Disques de l'extension. Un nom deja pris dans le Pico cache celui de la carte.
static void f_ext_lit(void) {
    lfs_dir_t d; struct lfs_info i, k;
    f_nextd = f_masques = 0;
    if (f_ext != X_PRET || lfs_dir_open(&fs2, &d, "/") < 0) return;
    while (lfs_dir_read(&fs2, &d, &i) > 0) {
        if (i.type != LFS_TYPE_DIR || i.name[0] == '.' || strlen(i.name) > 16) continue;
        if (f_nextd == NB_EXT || (fs_ok && lfs_stat(&fs, i.name, &k) >= 0)) { f_masques++; continue; }
        strcpy(f_extd[f_nextd++], i.name);
    }
    lfs_dir_close(&fs2, &d);
}
// Jamais de formatage ici : une carte inconnue reste telle quelle tant qu'on ne demande pas de la preparer.
static void f_ext_monte(const struct lfs_config *c) {
    if (f_ext == X_PRET) lfs_unmount(&fs2);
    f_ext = !c ? X_ABSENT : lfs_mount(&fs2, c) >= 0 ? X_PRET : X_VIERGE;
    f_ext_lit();
}
static int f_ext_formate(const struct lfs_config *c, uint32_t blocs) {
    if (!c) return E_DISQUE;
    for (int i = 0; i < NB_OUVERTS; i++) if (f_ouv[i].used && f_vol(f_ouv[i].ch) == &fs2) return E_OUVERT;
    if (f_ext == X_PRET) lfs_unmount(&fs2);
    f_ext = X_VIERGE; f_nextd = 0;
    struct lfs_config k = *c; k.block_count = blocs;
    if (lfs_format(&fs2, &k) < 0) return E_DISQUE_ERR;
    f_ext_monte(c);
    return f_ext == X_PRET ? 0 : E_DISQUE_ERR;
}
static void f_init(const struct lfs_config *c) {
    memset(f_ident, ' ', sizeof f_ident); memset(f_com, 0, sizeof f_com);
    for (int i = 1; i < 32; i++) f_com[i][0] = 0xFF;
    if (!f_monte(c)) return;
    if (fs.block_count < FS_BLOCS) lfs_fs_grow(&fs, FS_BLOCS);
    fs_ok = true;
    lfs_file_t f; memset(f_mont, 0, sizeof f_mont);
    if (f_open1(&f, ".montage", LFS_O_RDONLY) >= 0) { lfs_file_read(V_DE(&f), &f, f_mont, sizeof f_mont); lfs_file_close(V_DE(&f), &f); }
    else { strcpy(f_mont[0], "SYSTEME"); strcpy(f_mont[1], "TRAVAIL"); f_montage_ecrire(); }
    for (int i = 0; i < NB_DISQUES; i++) { f_mont[i][NOM_DISQUE - 1] = 0; if (f_mont[i][0] && f_vol(f_mont[i]) == &fs && !X_ATTENDU) lfs_mkdir(&fs, f_mont[i]); }
    lfs_mkdir(&fs, ".imp");
}
static uint32_t f_libre_ko(lfs_t *v) {
    lfs_ssize_t u = lfs_fs_size(v);
    return u < 0 ? 0 : (v->block_count - u) * (v->cfg->block_size / 1024);
}

// ---- reservations et droits ----
static int f_reserve(const char *ch, uint8_t poste) {       // fichier entier reserve par un autre ?
    for (int i = 0; i < NB_RESERVES; i++) if (f_res[i].poste && !f_res[i].enr && f_res[i].poste != poste && !strcmp(f_res[i].ch, ch)) return E_RESERVE;
    return 0;
}
static int f_occupe(const char *ch) { for (int i = 0; i < NB_OUVERTS; i++) if (f_ouv[i].used && !strcmp(f_ouv[i].ch, ch)) return E_OUVERT; return 0; }
static int f_droit(const char *ch, uint8_t poste) {         // modification permise ?
    uint8_t h[TETE]; int e = f_lire_tete(ch, h, NULL);
    if (e) return e;
    if ((e = f_reserve(ch, poste))) return e;
    if (!f_est_nr(h)) return E_SANS_ENTETE;
    if (memcmp(h + 8, "        ", 8) && memcmp(h + 8, f_ident[poste], 8)) return E_MAUVAISE_ID;
    return h[23] == 0xFF ? E_LECTURE_SEULE : 0;
}

// ---- fichiers ouverts ----
static int f_fermer(ouvert_t *o) {
    if (o->ecr && o->sale && o->entete) {
        uint8_t h[TETE];
        lfs_file_seek(V_DE(&o->f), &o->f, 0, LFS_SEEK_SET);
        if (lfs_file_read(V_DE(&o->f), &o->f, h, TETE) == TETE) {
            uint32_t l = o->len + TETE;
            h[19] = l; h[20] = l >> 8; h[21] = l >> 16; f_dates(h, false);
            lfs_file_seek(V_DE(&o->f), &o->f, 0, LFS_SEEK_SET);
            lfs_file_write(V_DE(&o->f), &o->f, h, TETE);
        }
    }
    int e = lfs_file_close(V_DE(&o->f), &o->f);
    o->used = 0;
    return f_err(e);
}
static ouvert_t *f_num(uint8_t nl, uint8_t poste) {
    if (!nl || nl > NB_OUVERTS) return NULL;
    ouvert_t *o = &f_ouv[nl - 1];
    return o->used && o->poste == poste ? o : NULL;
}
static int f_ouvrir(const char *ch, uint8_t poste, bool ecr, uint8_t *nl) {
    int e, libre = -1;
    for (int i = 0; i < NB_OUVERTS; i++) {
        if (!f_ouv[i].used) { if (libre < 0) libre = i; continue; }
        if (strcmp(f_ouv[i].ch, ch)) continue;
        if (f_ouv[i].ecr) return f_ouv[i].poste == poste ? E_DEJA_ECR : E_ECR_AUTRE;
        if (ecr) return E_DEJA_LEC;
    }
    if ((e = f_reserve(ch, poste))) return e;
    if (ecr && (e = f_droit(ch, poste))) return e;
    if (libre < 0) return E_TABLE_FI;
    ouvert_t *o = &f_ouv[libre];
    o->c = (struct lfs_file_config){ .buffer = o->b };
    e = f_openv(&o->f, ch, ecr ? LFS_O_RDWR : LFS_O_RDONLY, &o->c);
    if (e < 0) return f_err(e);
    uint8_t h[TETE] = { 0 };
    lfs_file_read(V_DE(&o->f), &o->f, h, TETE);
    uint32_t t = lfs_file_size(V_DE(&o->f), &o->f);
    o->entete = t >= TETE && f_est_nr(h);
    o->type = o->entete ? h[17] : 1; o->mode = o->entete ? h[18] : 0xFF;
    o->len = o->entete ? f_long(h, t) : t;
    o->used = 1; o->poste = poste; o->ecr = ecr; o->sale = 0;
    strcpy(o->ch, ch);
    *nl = libre + 1;
    return 0;
}
static int f_creer(const char *ch, uint8_t poste, uint8_t type, uint8_t mode, uint8_t ord, uint8_t appl) {
    lfs_file_t f; uint8_t h[TETE];
    int e = f_open1(&f, ch, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_EXCL);
    if (e < 0) return f_err(e);
    f_entete(h, f_ident[poste], type, mode, ord, appl, 0);
    if (f_temp[poste]) h[22] = 1;                           // repere des fichiers temporaires (octet inutilise a l'origine)
    e = lfs_file_write(V_DE(&f), &f, h, TETE);
    int e2 = lfs_file_close(V_DE(&f), &f);
    return f_err(e < 0 ? e : e2);
}
static int f_lire(ouvert_t *o, uint32_t pos, uint8_t *b, uint32_t n) {
    if (lfs_file_seek(V_DE(&o->f), &o->f, pos + (o->entete ? TETE : 0), LFS_SEEK_SET) < 0) return -1;
    return lfs_file_read(V_DE(&o->f), &o->f, b, n);
}
static int f_ecrire(ouvert_t *o, uint32_t pos, const uint8_t *b, uint32_t n) {
    uint32_t t = o->entete ? TETE : 0;
    if (pos > o->len && (pos - o->len) / 1024 + 8 > f_libre_ko(V_DE(&o->f))) return E_PLEIN;       // le trou est rempli de zeros, comme sous MS-DOS
    if (lfs_file_seek(V_DE(&o->f), &o->f, pos + t, LFS_SEEK_SET) < 0) return E_DISQUE_ERR;
    int e = lfs_file_write(V_DE(&o->f), &o->f, b, n);
    if (e < 0) return f_err(e);
    if (pos + n > o->len) o->len = pos + n;
    o->sale = 1;
    return 0;
}
static void f_quitte(uint8_t p) {                           // CLEAR : tout ce que le poste tenait
    for (int i = 0; i < NB_OUVERTS; i++) if (f_ouv[i].used && f_ouv[i].poste == p) f_fermer(&f_ouv[i]);
    for (int i = 0; i < NB_RESERVES; i++) if (f_res[i].poste == p) f_res[i].poste = 0;
    memset(f_ident[p], ' ', 8);
    memset(f_com[p], 0, 32);
}
static int f_copier(const char *a, const char *b, uint8_t poste) {
    lfs_file_t s, d; uint8_t t[256]; int e, n; struct lfs_info i; bool neuf = lfs_stat(f_vol(b), b, &i) < 0;
    if ((e = f_open1(&s, a, LFS_O_RDONLY)) < 0) return f_err(e);
    if ((e = f_open2(&d, b, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC)) < 0) { lfs_file_close(V_DE(&s), &s); return f_err(e); }
    bool prem = true;
    while ((n = lfs_file_read(V_DE(&s), &s, t, sizeof t)) > 0) {
        if (prem && n >= TETE && f_est_nr(t)) { memcpy(t + 8, f_ident[poste], 8); f_dates(t, true); }
        prem = false;
        if ((e = lfs_file_write(V_DE(&d), &d, t, n)) < 0) break;
    }
    lfs_file_close(V_DE(&s), &s);
    int e2 = lfs_file_close(V_DE(&d), &d);
    if (e < 0) { if (neuf) lfs_remove(f_vol(b), b); return f_err(e); }      // disque plein : l'ancien fichier reste intact
    return f_err(e2);
}
static bool f_filtre(const uint8_t *f, const uint8_t *n) {
    for (int i = 0; i < 11; i++) { uint8_t c = f[i] >= 'a' && f[i] <= 'z' ? f[i] - 32 : f[i]; if (c != '?' && c != n[i]) return false; }
    return true;
}
// Remplit b de descriptions de 17 octets ; renvoie leur nombre, *fin si le catalogue est epuise
static int f_catalogue(uint8_t p, uint8_t d, const uint8_t *filtre, bool premier, uint8_t *b, int max, bool *fin) {
    lfs_dir_t dir; struct lfs_info i; int n = 0, k = 0;
    if (premier) f_cat[p] = 0;
    *fin = true;
    lfs_t *v = f_vol(f_mont[d - 1]);
    if (lfs_dir_open(v, &dir, f_mont[d - 1]) < 0) return 0;
    while (lfs_dir_read(v, &dir, &i) > 0) {
        if (i.type != LFS_TYPE_REG) continue;
        if (k++ < f_cat[p]) continue;
        uint8_t nom[11]; f_eclate(i.name, nom);
        if (!f_filtre(filtre, nom)) { f_cat[p] = k; continue; }
        if (n == max) { *fin = false; break; }
        uint8_t *e = b + 17 * n++, h[TETE]; char ch[40];
        uint32_t t = i.size;
        snprintf(ch, sizeof ch, "%s/%.12s", f_mont[d - 1], i.name);
        memcpy(e, nom, 11);
        e[14] = e[15] = 1; e[16] = 86;
        if (!f_lire_tete(ch, h, NULL) && f_est_nr(h)) { t = f_long(h, t) + TETE; e[14] = h[31]; e[15] = h[30]; e[16] = h[29] % 100; }
        e[11] = t >> 16; e[12] = t >> 8; e[13] = t;
        f_cat[p] = k;
    }
    lfs_dir_close(v, &dir);
    return n;
}

// ---- fichiers indexes : CATENR (224 x 4) puis TAB (512 x 2), blocs de 512 octets, mots petit-boutistes ----
#define X_ENR 224
#define X_BLOCS 512
static uint8_t x_t[TETE + 1920];
#define X16(p) ((p)[0] | (p)[1] << 8)
static void x_put(uint8_t *p, unsigned v) { p[0] = v; p[1] = v >> 8; }
static uint8_t *x_cat(int i) { return x_t + TETE + 4 * i; }
static uint8_t *x_tab(int i) { return x_t + 1024 + 2 * i; }
static lfs_file_t x_f;
static int x_ouvrir(const char *ch, uint8_t p, bool ecr) {
    int e;
    if (f_occupe(ch)) return E_OUVERT;
    if ((e = f_reserve(ch, p)) || (ecr && (e = f_droit(ch, p)))) return e;
    if ((e = f_open2(&x_f, ch, ecr ? LFS_O_RDWR : LFS_O_RDONLY)) < 0) return f_err(e);
    if (lfs_file_read(V_DE(&x_f), &x_f, x_t, 2048) != 2048 || !f_est_nr(x_t) || x_t[17] != 5) { lfs_file_close(V_DE(&x_f), &x_f); return E_NON_INDEXE; }
    return 0;
}
static int x_creer(const char *ch, uint8_t p, uint8_t ord, uint8_t appl) {
    f_entete(x_t, f_ident[p], 5, 0, ord, appl, 1920);
    memset(x_t + TETE, 0xFF, 1920);
    x_put(x_tab(0), 1); x_put(x_tab(1), 0x8200); x_put(x_tab(2), 3); x_put(x_tab(3), 0x8200);
    int e = f_open2(&x_f, ch, LFS_O_RDWR | LFS_O_CREAT | LFS_O_EXCL);
    if (e < 0) return f_err(e);
    e = lfs_file_write(V_DE(&x_f), &x_f, x_t, 2048);
    return e < 0 ? f_err(e) : 0;
}
static int x_fermer(bool maj) {
    int e = 0;
    if (maj) {
        uint32_t l = lfs_file_size(V_DE(&x_f), &x_f);
        x_t[19] = l; x_t[20] = l >> 8; x_t[21] = l >> 16; f_dates(x_t, false);
        lfs_file_seek(V_DE(&x_f), &x_f, 0, LFS_SEEK_SET);
        e = lfs_file_write(V_DE(&x_f), &x_f, x_t, 2048);
    }
    int e2 = lfs_file_close(V_DE(&x_f), &x_f);
    return f_err(e < 0 ? e : e2);
}
static bool x_valide(unsigned n) { return n >= 1 && n <= 32000; }
static int x_cherche(unsigned enr) { for (int i = 0; i < X_ENR; i++) if ((unsigned)X16(x_cat(i)) == enr) return i; return -1; }
static unsigned x_suivant(unsigned enr) {
    unsigned m = 0;
    for (int i = 0; i < X_ENR; i++) { unsigned v = X16(x_cat(i)); if (x_valide(v) && v > enr && (!m || v < m)) m = v; }
    return m;
}
static void x_oter(int i) {
    unsigned b = X16(x_cat(i) + 2);
    for (int g = 0; g < X_BLOCS && b < X_BLOCS; g++) { unsigned s = X16(x_tab(b)); x_put(x_tab(b), 0xFFFF); if (s & 0x8000) break; b = s; }
    x_put(x_cat(i), 0); x_put(x_cat(i) + 2, 0);
}
static int x_bloc(void) { for (int i = 4; i < X_BLOCS; i++) if (X16(x_tab(i)) == 0xFFFF) return i; return -1; }
static int x_reserve(const char *ch, unsigned enr, uint8_t p) {
    for (int i = 0; i < NB_RESERVES; i++) if (f_res[i].poste && f_res[i].poste != p && f_res[i].enr == enr && !strcmp(f_res[i].ch, ch)) return E_ENR_RESERVE;
    return 0;
}
static bool x_partiel(const char *ch) { for (int i = 0; i < NB_RESERVES; i++) if (f_res[i].poste && f_res[i].enr && !strcmp(f_res[i].ch, ch)) return true; return false; }
// lit n octets a partir de off ; renvoie la quantite lue, *fin si on atteint la fin ; -1 : offset trop grand
static int x_lire(int i, uint32_t off, uint8_t *b, uint32_t n, bool *fin) {
    unsigned bl = X16(x_cat(i) + 2); uint32_t pos = 0, lu = 0;
    *fin = false;
    for (int g = 0; g < X_BLOCS && bl < X_BLOCS; g++) {
        unsigned s = X16(x_tab(bl)); uint32_t l = s & 0x8000 ? s & 0x3FF : 512;
        while (lu < n && off + lu >= pos && off + lu < pos + l) {
            uint32_t o = off + lu - pos, k = F_MIN(l - o, n - lu);
            lfs_file_seek(V_DE(&x_f), &x_f, bl * 512 + o, LFS_SEEK_SET);
            if (lfs_file_read(V_DE(&x_f), &x_f, b + lu, k) != (int)k) return -1;
            lu += k;
        }
        pos += l;
        if (s & 0x8000) { *fin = off + lu >= pos; return off > pos ? -1 : (int)lu; }
        bl = s;
    }
    return -1;
}
// ajoute a la suite de l'enregistrement (off = longueur deja ecrite)
static int x_ecrire(int i, uint32_t off, const uint8_t *b, uint32_t n) {
    static const uint8_t z[512]; uint32_t fait = 0, pos = 0; int bl = X16(x_cat(i) + 2), e;
    for (;;) {
        unsigned s = X16(x_tab(bl)); uint32_t l = s & 0x8000 ? s & 0x3FF : 512;
        if (s & 0x8000) {
            if (pos + l != off + fait) return E_ENR_OFFSET;
            uint32_t k = F_MIN(512 - l, n - fait);
            if (lfs_file_size(V_DE(&x_f), &x_f) < bl * 512) return E_DISQUE_ERR;
            if (lfs_file_size(V_DE(&x_f), &x_f) == bl * 512) { lfs_file_seek(V_DE(&x_f), &x_f, 0, LFS_SEEK_END); if ((e = lfs_file_write(V_DE(&x_f), &x_f, z, 512)) < 0) return f_err(e); }
            lfs_file_seek(V_DE(&x_f), &x_f, bl * 512 + l, LFS_SEEK_SET);
            if (k && (e = lfs_file_write(V_DE(&x_f), &x_f, b + fait, k)) < 0) return f_err(e);
            fait += k; l += k;
            x_put(x_tab(bl), 0x8000 | l);
            if (fait == n) return 0;
            int nv = x_bloc();
            if (nv < 0) return E_ENR_PLEIN;
            x_put(x_tab(nv), 0x8000); x_put(x_tab(bl), nv);
            continue;
        }
        pos += 512; bl = s;
    }
}
