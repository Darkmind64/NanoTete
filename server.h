// Tete de reseau : protocole d'apres le manuel technique du Nanoreseau et la these de P. Loosfelt.
// Pas de materiel ici : les fonctions hal_* sont fournies par main.c ou par le test sur PC.
#pragma once
#ifndef RAPIDE                       // code execute depuis la RAM : le poste n'attend la reponse que 450 us environ
#define RAPIDE
#define RAPIDE_D
#endif
#ifndef CAPTURE_ARME                 // analyseur logique : rearme a chaque ordre, fige au premier rate
#define CAPTURE_ARME()
#define CAPTURE_FIGE()
#endif
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "files.h"
#include "reglages.h"
#define X_ATTENDU R.ext              // une disquette montee mais introuvable est peut-etre sur l'extension
#include "fic.h"

void hal_send3(uint8_t dst, uint8_t ctrl, uint32_t gap, int lead);  // trame de 3 octets
void hal_prep(const uint8_t *d, size_t n, int lead);                // encode a l'avance une trame longue
void hal_fire(uint32_t gap);                                        // l'emet
void hal_echo_tx(uint32_t gap, uint32_t len);                       // horloge seule
bool hal_echo_rx(uint32_t timeout);                                 // attend horloge puis silence
int  hal_recv(uint8_t *b, size_t max, uint32_t timeout);            // trame valide pour nous, -1 sinon
void hal_wait(uint32_t us);
void hal_ext_monte(void);          // extension : cherche et monte
int  hal_ext_formate(void);         // la prepare, en effacant tout
uint32_t hal_ext_ko(void);          // taille du materiel trouve

enum { S_APPEL, S_INIT, S_DEMANDE, S_CHARGE, S_CHARGE_OK, S_LANCE, S_LIBERE, S_REPRISE, S_ECHEC, S_REFUS, S_INCONNU, S_MESSAGE, S_LISTING, S_DIFFUSE, S_ECRAN, S_SERVI, S_PARTI };
enum { P_ABSENT, P_CONNEXION, P_ATTENTE, P_CHARGE, P_ACTIF, P_ERREUR, P_LIBRE };
void hal_evt(uint8_t type, uint8_t poste, uint32_t a, uint32_t b, const char *txt);

typedef struct {
    uint8_t  etat, ord;
    char     fichier[13];
    uint32_t fait, total, appels, reprises, vu_ms;
} poste_t;
static volatile poste_t postes[32];
// Qualite de la liaison, par poste. Un essai = un ordre du serveur a un poste deja en attente ; il reussit ou il est repete.
typedef struct {
    uint32_t essais, echo, acquit, lecture, fin;    // rates : pas d'echo, pas d'acquit, bloc du poste illisible, deconnexion
    uint32_t prises, sans;                          // appels du serveur : aboutis, sans reponse
    uint32_t emis, recus;                           // octets utiles
    uint32_t d_som, d_nb; uint16_t d_min, d_max;    // delai avant l'echo, en us
    uint16_t e_min, e_max;                          // longueur de l'echo, en fronts d'horloge
} qual_t;
static volatile qual_t qual[32];
static uint16_t s_delai, s_echo;                    // dernier echo, mesure par hal_echo_rx
RAPIDE static void s_note_echo(uint8_t p) {
    volatile qual_t *q = &qual[p];
    if (!s_echo) return;
    if (!q->d_nb || s_delai < q->d_min) q->d_min = s_delai;
    if (s_delai > q->d_max) q->d_max = s_delai;
    if (!q->d_nb || s_echo < q->e_min) q->e_min = s_echo;
    if (s_echo > q->e_max) q->e_max = s_echo;
    q->d_som += s_delai; q->d_nb++;
}
static volatile bool s_muet;                        // prise en main : rien dans les journaux
static volatile uint8_t s_ailleurs[32];             // ce poste en appelle un autre (NODE:, CLONE) : ne pas l'interrompre
static bool t_ok[32];                               // moniteur reconnu ; oublie quand le poste redemarre

typedef struct { uint8_t p, n, clen, ord, appl; bool force; uint8_t cons[64]; } lien_t;     // liaison en cours
#include "virtuel.h"
static uint8_t s_buf[1100], s_rx[1100];
RAPIDE_D static uint8_t S_GAP[5] = { 80, 50, 120, 30, 150 };

#define S_BLOC 1024

static uint8_t s_neuf;                              // appel initial recu a la place de la reponse attendue
RAPIDE static bool s_ack(lien_t *l, uint8_t want, uint8_t mask) {
    int n = hal_recv(s_rx, sizeof s_rx, R.att_acquit);
    s_neuf = n == 3 && s_rx[2] == l->p && (s_rx[1] & 0xF0) == 0xF0 ? s_rx[1] : 0;
    return n == 3 && s_rx[2] == l->p && (s_rx[1] & mask) == want;
}
static void s_retry(lien_t *l, const char *quoi, int essai) {
    volatile qual_t *q = &qual[l->p];
    CAPTURE_FIGE();
    postes[l->p].reprises++;
    switch (quoi[0]) { case 'p': q->echo++; break; case 'l': q->lecture++; break; case 'd': q->fin++; break; default: q->acquit++; }
    if (!s_muet) hal_evt(S_REPRISE, l->p, essai + 1, l->n, quoi);
    hal_wait(R.pause);
}
// Echange double : ordre, echo du poste, trame longue, acquit (E0 + numero du courrier suivant)
// L'ordre porte la longueur / 4 pour une consigne (pilote CTNR3.SYS, 0273h), le numero de courrier sinon.
RAPIDE static bool s_double(lien_t *l, uint8_t ordre, const uint8_t *d, size_t n, const char *quoi) {
    uint8_t suiv = (l->n + 1) & 7;
    uint8_t c = ordre | (ordre == 0xD0 ? n / 4 : l->n);
    s_buf[0] = l->p; s_buf[1] = l->n; s_buf[2] = 0;
    memcpy(s_buf + 3, d, n);
    for (int e = 0; e < R.essais; e++) {
        CAPTURE_ARME();
        qual[l->p].essais++;
        hal_prep(s_buf, n + 3, e & 1 ? R.fanions + 6 : R.fanions);
        hal_send3(l->p, c, R.silence, e & 1 ? 2 * R.fanions : R.fanions);
        if (hal_echo_rx(R.att_echo)) {
            hal_fire(e ? S_GAP[e % 5] : R.trame);
            if (s_ack(l, 0xE0 | suiv, 0xFF)) { l->n = suiv; qual[l->p].emis += n; s_note_echo(l->p); return true; }
            s_retry(l, quoi, e);
        } else s_retry(l, "pas d'echo", e);
    }
    return false;
}
static uint8_t s_cta;                                   // code tache application de la prochaine consigne
RAPIDE static bool s_consigne(lien_t *l, uint8_t ctr, uint16_t nb, uint8_t page, uint16_t adr, const uint8_t *dk, size_t ndk) {
    uint8_t c[64] = { ctr, s_cta, nb >> 8, nb, page, adr >> 8, adr, l->ord, l->appl };
    if (ndk > 48) return false;
    if (ndk) memcpy(c + 9, dk, ndk);
    if (v_on) { v_envoi(l, 0xD0, c, (9 + ndk + 3) & ~3u); return v_consigne(c, 9 + ndk); }
    return s_double(l, 0xD0, c, (9 + ndk + 3) & ~3u, "consigne");
}
RAPIDE static bool s_libere(lien_t *l) {
    if (v_on) { v_trame(l, true, 0xC0, NULL, 0); v_trame(l, false, 0xE0 | l->n, NULL, 0); return true; }
    for (int e = 0; e < 5; e++) {
        qual[l->p].essais++;
        hal_send3(l->p, 0xC0, R.silence, e & 1 ? 2 * R.fanions : R.fanions);
        if (s_ack(l, 0xE0, 0xF0)) return true;
        s_retry(l, "deconnexion", e);
    }
    return false;
}
static bool s_echec(lien_t *l, const char *quoi) {
    postes[l->p].etat = P_ERREUR;
    hal_evt(S_ECHEC, l->p, l->n, 0, quoi);
    s_libere(l);
    return false;
}
static bool s_compte_rendu_n(lien_t *l, const uint8_t *d, size_t n) {
    if (!s_consigne(l, 6, 0, 0, 0, d, n)) return s_echec(l, "compte rendu");
    hal_wait(1200);                                 // le poste recopie le compte rendu avant de reecouter la ligne
    if (!s_libere(l)) return s_echec(l, "liberation");
    postes[l->p].etat = P_ACTIF;
    hal_evt(d[0] && d[0] != E_FIN && d[0] != E_FINCAT && d[0] != E_FINSPOOL ? S_REFUS : S_SERVI, l->p, d[0], l->cons[0] << 8 | l->cons[1], "");
    return true;
}
static bool s_compte_rendu(lien_t *l, uint8_t code) { return s_compte_rendu_n(l, &code, 1); }
static const fichier_t *s_cherche(const char *nom11) {
    for (int i = 0; i < NB_FICHIERS; i++) if (!memcmp(FICHIERS[i].nom, nom11, 11)) return &FICHIERS[i];
    return NULL;
}
// Transferts avec la memoire du poste, par blocs. L'adresse et la page sont celles de sa consigne.
static uint8_t s_blk[S_BLOC];
static bool s_vers_poste(lien_t *l, uint8_t page, uint16_t adr, const uint8_t *d, uint32_t n) {
    if (v_on) { v_annonce(l, page, adr, n); v_envoi(l, 0x80, d, n); return v_ecrit(page, adr, d, n); }
    return s_consigne(l, 0, n, page, adr, NULL, 0) && s_double(l, 0x80, d, n, "bloc de donnees");
}
static bool s_du_poste(lien_t *l, uint8_t page, uint16_t adr, uint8_t *d, uint32_t n) {
    if (v_on) {
        bool ok = v_lit(page, adr, d, n);
        v_annonce(l, page, adr, n); v_trame(l, true, 0xB0 | l->n, NULL, 0);
        if (ok) { v_trame(l, false, l->n, d, n); l->n = (l->n + 1) & 7; }
        return ok;
    }
    if (!s_consigne(l, 0, n, page, adr, NULL, 0)) return false;
    for (int e = 0; e < R.essais; e++) {
        CAPTURE_ARME();
        qual[l->p].essais++;
        hal_send3(l->p, 0xB0 | l->n, R.silence, e & 1 ? 2 * R.fanions : R.fanions);
        int r = hal_recv(s_rx, sizeof s_rx, R.att_acquit + n * 20);
        if (r == (int)n + 3 && s_rx[2] == l->p && (s_rx[1] & 7) == l->n) { memcpy(d, s_rx + 3, n); qual[l->p].recus += n; l->n = (l->n + 1) & 7; return true; }
        s_retry(l, "lecture du poste", e);
    }
    return false;
}
static void s_joli(const char *n, char *o) {        // "MENU    TO7" -> "MENU.TO7"
    int k = 0;
    for (int i = 0; i < 8 && n[i] != ' '; i++) o[k++] = n[i] >= 32 && n[i] < 127 ? n[i] : '?';
    o[k++] = '.';
    for (int i = 8; i < 11 && n[i] != ' '; i++) o[k++] = n[i] >= 32 && n[i] < 127 ? n[i] : '?';
    o[k] = 0;
}
// Module executable : integre au firmware ou pris sur un disque
typedef struct { const uint8_t *mem; uint32_t taille; lfs_file_t f; char nom[13]; } src_t;
static src_t s_src;
static bool s_src_lire(uint32_t p, uint8_t *b, uint32_t n) {
    if (p + n > s_src.taille) return false;
    if (s_src.mem) { memcpy(b, s_src.mem + p, n); return true; }
    return lfs_file_seek(V_DE(&s_src.f), &s_src.f, p, LFS_SEEK_SET) >= 0 && lfs_file_read(V_DE(&s_src.f), &s_src.f, b, n) == (int)n;
}
static bool s_src_ouvrir(uint8_t disque, const uint8_t *nom11) {
    char ch[40];
    s_joli((const char *)nom11, s_src.nom);
    s_src.mem = NULL;
    if (fs_ok && !f_chemin(disque ? disque : 1, nom11, ch) && f_open1(&s_src.f, ch, LFS_O_RDONLY) >= 0) { s_src.taille = lfs_file_size(V_DE(&s_src.f), &s_src.f); return true; }
    const fichier_t *f = s_cherche((const char *)nom11);        // secours : modules systeme du firmware
    if (!f) return false;
    s_src.mem = f->data; s_src.taille = f->taille;
    return true;
}
static void s_src_fermer(void) { if (!s_src.mem) lfs_file_close(V_DE(&s_src.f), &s_src.f); }
// Controle la source ouverte avant de deranger le poste. Format etendu du MO5 : pages $80 a $83, les 4 plans de la cartouche de 64 Ko
static struct { uint32_t total, exec; uint8_t appl, octet; bool carte; } s_mod;
static uint8_t s_defaut;                            // pourquoi s_charge a renonce : E_ABSENT, E_BINAIRE
static bool s_controle(uint8_t ord) {
    uint32_t total = 0, exec = 0x10000;
    uint8_t appl = 0, octet = 0, r[6]; bool carte = false;
    for (uint32_t p = 128; s_src_lire(p, r, 6); ) {
        uint32_t n = r[1] << 8 | r[2];
        if (r[0] == 1) { appl = r[2]; octet = r[3]; p += 38; }
        else if (r[0] == 2 && p + 6 + n <= s_src.taille) { if (r[5] && (ord != 1 || (r[5] & 0xFC) != 0x80)) break; carte |= r[5]; total += n; p += 6 + n; }
        else { if (r[0] == 3 && (!r[5] || ord == 1)) exec = r[3] << 8 | r[4]; break; }
    }
    s_mod.total = total; s_mod.exec = exec; s_mod.appl = appl; s_mod.octet = octet; s_mod.carte = carte;
    if (exec <= 0xFFFF && total) return true;
    s_defaut = E_BINAIRE;
    return false;
}
static bool s_plan(lien_t *l, uint8_t v) {          // LDA #v ; STA $A7CB ; RTS
    const uint8_t c[6] = { 0x86, v, 0xB7, 0xA7, 0xCB, 0x39 };
    bool ok = s_consigne(l, 2, 0, 0, 0, c, 6);
    hal_wait(300);
    return ok;
}
// Charge la source ouverte et controlee dans le poste puis la lance
static bool s_charge0(lien_t *l) {
    volatile poste_t *P = &postes[l->p];
    uint32_t total = s_mod.total, exec = s_mod.exec;
    uint8_t appl = s_mod.appl, octet = s_mod.octet, r[6];
    if (s_mod.carte) {                              // comme NR33 : la cartouche est-elle la ?
        uint8_t a[2] = { 0x5A, 0xA5 }, b[2] = { 0, 0 };
        bool ok = s_plan(l, 0x0C) && s_vers_poste(l, 0, 0xEFFA, a, 2) && s_du_poste(l, 0, 0xEFFA, b, 2);
        s_plan(l, 0);
        if (!ok || memcmp(a, b, 2)) { hal_evt(S_ECHEC, l->p, 0, 0, "pas de cartouche de 64 Ko"); s_defaut = E_BINAIRE; return false; }
    }
    s_defaut = 0;
    for (int i = 0; i < 13; i++) P->fichier[i] = s_src.nom[i];
    P->fait = 0; P->total = total; P->etat = P_CHARGE;
    f_quitte(l->p);
    f_com[l->p][0] = l->ord; f_com[l->p][1] = appl;
    hal_evt(S_CHARGE, l->p, total, 0, s_src.nom);
    for (uint32_t p = 128; s_src_lire(p, r, 6) && r[0] != 3; ) {
        if (r[0] == 1) { p += 38; continue; }
        uint32_t n = r[1] << 8 | r[2], adr = r[3] << 8 | r[4];
        if (s_mod.carte && !s_plan(l, r[5] ? 0x0C | (r[5] & 3) : 0)) return s_echec(l, "choix du plan memoire");
        for (uint32_t o = 0; o < n; ) {
            uint32_t k = F_MIN(n - o, R.bloc);
            s_src_lire(p + 6 + o, s_blk, k);
            if (!s_vers_poste(l, 0, adr + o, s_blk, k)) return s_echec(l, "envoi du bloc");
            o += k; P->fait += k;
        }
        p += 6 + n;
    }
    hal_evt(S_CHARGE_OK, l->p, total, 0, s_src.nom);
    if (octet & 0x40) {                             // LDA #appl ; STA code application ; RTS (sequence de NR33)
        uint8_t c[6] = { 0x86, appl, 0xB7, l->ord == 1 ? 0x1F : 0x5F, 0xF7, 0x39 };
        if (!s_consigne(l, 2, 0, 0, 0, c, 6)) return s_echec(l, "code application");
    }
    uint8_t j[9] = { 0x1A, 0xFF, 0x10, 0xCE, l->ord == 1 ? 0x20 : 0x60, 0xCC, 0x7E, exec >> 8, exec };  // pile propre si le module est impose
    int d = l->force ? 0 : 6;                       // JMP exec, differe jusqu'a la deconnexion (bit 7)
    if (!s_consigne(l, 0x82, 0, 0, 0, j + d, 9 - d)) return s_echec(l, "ordre de lancement");
    if (!s_libere(l)) return s_echec(l, "lancement");
    P->etat = P_ACTIF;
    hal_evt(S_LANCE, l->p, exec, 0, s_src.nom);
    return true;
}
static bool s_charge(lien_t *l, uint8_t disque, const uint8_t *nom11) {
    s_defaut = E_ABSENT;
    if (!s_src_ouvrir(disque, nom11)) return false;
    if (s_controle(l->ord)) s_charge0(l);
    s_src_fermer();
    return !s_defaut;                               // un echec en cours de route est deja signale
}
static void s_systeme(lien_t *l) { if (!s_charge(l, 1, (const uint8_t *)(l->ord == 1 ? "MENU    MO5" : "MENU    TO7"))) s_compte_rendu(l, E_BINAIRE); }

#include "services.h"

static void s_demande(lien_t *l) {
    const uint8_t *c = l->cons;
    uint8_t ctr = c[0] & 0x3F, cta = c[1];
    if (ctr == 0) {                                 // initialisation : signature de l'application
        static const char *M[] = { "TO7", "MO5", "TO7/70" };
        hal_evt(S_INIT, l->p, c[7], 0, c[7] < 3 ? M[c[7]] : "?");
        f_quitte(l->p); t_ok[l->p] = false;
        if (l->clen >= 41) {
            const uint8_t *t = NR3_DAT; uint32_t n = NR3_TAILLE; char ch[40]; lfs_file_t f;     // table des signatures : lecteur A, sinon firmware
            if (fs_ok && !f_chemin(1, (const uint8_t *)"NR3     DAT", ch) && f_open1(&f, ch, LFS_O_RDONLY) >= 0) {
                int k = lfs_file_read(V_DE(&f), &f, s_blk, S_BLOC); lfs_file_close(V_DE(&f), &f);
                uint32_t o = k >= TETE && f_est_nr(s_blk) ? TETE : 0;
                if (k > (int)o) { t = s_blk + o; n = k - o; }
            }
            if (n > 0x1C) for (uint32_t i = 0; i < t[0x1B] && 0x1C + 44 * (i + 1) <= n; i++) {
                uint8_t s[44]; memcpy(s, t + 0x1C + 44 * i, 44);
                if (!memcmp(s, c + 9, 32) && s_charge(l, 1, s + 33)) return;
            }
            bool mo5 = l->ord == 1 && (c[9] == '?' || (c[9] == 'A' && !c[10])), to7 = l->ord != 1 && !memcmp(c + 9, " BASIC MICROSOFT", 16);
            if ((mo5 || to7) && s_charge(l, 1, (const uint8_t *)(mo5 ? "MENU    MO5" : "MENU    TO7"))) return;     // sans table : le menu, si un BASIC est present
        }
        hal_evt(S_INCONNU, l->p, 0, 0, "");
        postes[l->p].etat = s_libere(l) ? P_LIBRE : P_ERREUR;
        return;
    }
    char nom[13] = "";
    if (l->clen >= 21 && ((ctr == 9 && (cta == 55 || cta == 34 || cta == 35 || cta == 36 || cta == 37 || cta == 39 || (cta >= 43 && cta <= 47) || cta >= 64)) || (ctr == 11 && cta > 1)))
        s_joli((const char *)c + 10, nom);
    if (ctr != 9 || cta < 40 || cta > 42) hal_evt(S_DEMANDE, l->p, ctr, cta, nom);
    if (ctr == 9 && cta == 55) {                    // CHBIN
        if (s_charge(l, c[9], c + 10)) return;
        uint8_t e = s_defaut;
        hal_evt(S_REFUS, l->p, e, 0, nom);
        if (c[21]) s_compte_rendu(l, e); else s_systeme(l);
    } else if (ctr == 9 && cta == 50) s_systeme(l);
    else s_service(l, ctr, cta);
}
// Appel initial recu : [0][F0 + longueur/4][poste]
RAPIDE static void s_appel(uint8_t ctrl, uint8_t p, uint32_t ms) {
    lien_t l = { .p = p, .clen = (ctrl & 15) * 4 };
    if (!p || p > 31 || l.clen < 12) return;
    volatile poste_t *P = &postes[p];
    if (ms) P->vu_ms = ms;
    v_poste[p] = false;                             // un vrai poste porte ce numero : il a la priorite
    int tours = 0;
    static uint8_t essai;
encore:;
    RAPIDE_D static uint8_t W[3] = { 100, 130, 80 };
    hal_echo_tx(essai % 3 ? W[essai % 3] : R.echo, 300);
    int n = hal_recv(s_rx, sizeof s_rx, 8000);
    if (n != l.clen + 3 || s_rx[1] || s_rx[2] != p) { essai++; P->etat = P_CONNEXION; return; }
    memcpy(l.cons, s_rx + 3, l.clen);
    l.ord = l.cons[7]; l.appl = l.cons[8];
    P->ord = l.ord; P->appels++; P->etat = P_ATTENTE;
    if (f_com[p][0] == 0xFF) { f_com[p][0] = l.ord; f_com[p][1] = l.appl; }
    bool ok = false;
    for (int e = 0; e < 3 && !ok; e++) {
        hal_send3(p, 0x90, 25, 2);
        ok = s_ack(&l, 0xA0, 0xF0);
        if (ok) l.n = s_rx[1] & 7;
        else if (s_neuf && (s_neuf & 15) * 4 >= 12) { l.clen = (s_neuf & 15) * 4; s_neuf = 0; if (++tours < 20) goto encore; }     // il recommence deja
    }
    hal_evt(S_APPEL, p, ok, l.clen, "");
    if (!ok) { P->etat = P_ERREUR; return; }
    s_demande(&l);
}
// Appel d'un poste emule : b = longueur, consigne, donnees ; la reponse remplace b
static int v_appel(uint8_t p, uint8_t *b, uint32_t len, uint32_t max, uint32_t *rep) {
    lien_t l = { .p = p };
    if (!p || p > 31 || !len || (l.clen = b[0]) < 12 || l.clen > 60 || len < 1u + l.clen) return E_PARAM;
    volatile poste_t *P = &postes[p];
    if (P->etat != P_ABSENT && !v_poste[p]) return E_IDENT_PRISE;   // un vrai poste porte ce numero
    memcpy(l.cons, b + 1, l.clen);
    l.ord = l.cons[7]; l.appl = l.cons[8];
    v_nz = len - 1 - l.clen; v_page = l.cons[4]; v_adr = l.cons[5] << 8 | l.cons[6];
    memmove(b + max - v_nz, b + 1 + l.clen, v_nz);
    v_zone = b + max - v_nz; v_out = b; v_len = 0; v_max = max - v_nz; v_trop = false;
    v_poste[p] = true; P->ord = l.ord; P->appels++; P->etat = P_ATTENTE;
    if (f_com[p][0] == 0xFF) { f_com[p][0] = l.ord; f_com[p][1] = l.appl; }
    v_trame(&l, false, 0xF0 | l.clen / 4, NULL, 0); v_trame(&l, false, 0, l.cons, l.clen);
    v_trame(&l, true, 0x90, NULL, 0); l.n = 1; v_trame(&l, false, 0xA1, NULL, 0);
    hal_evt(S_APPEL, p, 1, l.clen, "");
    v_on = true; s_demande(&l); v_on = false;
    *rep = v_len;
    return v_trop ? E_BUFFER : 0;
}
#include "central.h"
