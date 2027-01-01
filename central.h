// Ordres donnes au central : le central appelle un poste, le met en attente (code tache 1) puis le pilote
#pragma once
#include <stdlib.h>
static bool s_prend_n(lien_t *l, uint8_t p, int essais) {
    if (s_ailleurs[p] || v_poste[p]) return false;  // un poste emule ne s'appelle pas par la ligne
    const uint8_t c[15] = { p, 0, 0, 1, 0, 0, 0, 0, 0, 0, postes[p].ord, 0 };
    memset(l, 0, sizeof *l);
    l->p = p; l->ord = postes[p].ord;
    for (int e = 0; e < essais; e++) {
        hal_prep(c, 15, R.fanions);
        hal_send3(p, 0xF3, 300, R.fanions);                                // appel initial, 12 octets de consigne
        if (!hal_echo_rx(8000)) { qual[p].sans++; hal_wait(6000 + 731 * (e & 7)); continue; }
        hal_fire(e % 5 ? S_GAP[e % 5] : R.trame);
        int n = hal_recv(s_rx, sizeof s_rx, 12000);                 // prise en charge
        if (n != 3 || s_rx[2] != p || (s_rx[1] & 0xF0) != 0x90) { qual[p].sans++; hal_wait(6000); continue; }
        hal_send3(p, 0xA1, 100, 10);                                // accord
        n = hal_recv(s_rx, sizeof s_rx, 12000);                     // le poste nous libere et passe en attente
        if (n == 3 && s_rx[2] == p && (s_rx[1] & 0xF0) == 0xC0) hal_send3(p, 0xE0, 100, 10);
        hal_wait(1500);
        if (postes[p].etat == P_ABSENT) postes[p].etat = P_ACTIF;
        l->n = 0;                                                   // CTNR3.SYS, 0428h : numerotation a partir de 0 dans ce sens
        s_cta = 0;
        qual[p].prises++;
        return true;
    }
    return false;
}
static bool s_prend(lien_t *l, uint8_t p) { return s_prend_n(l, p, 40); }
// Moniteurs reconnus : GETC rend le caractere en attente ("car") avant de lire le clavier ; "lig" est la ligne du curseur
typedef struct { uint16_t getc; uint8_t sig[3]; uint16_t car, lig; } moniteur_t;
static const moniteur_t MONIT[2] = { { 0xF1AF, { 0xD6, 0x72, 0x27 }, 0x6072, 0x601B },      // TO7/70 : LDB <$72 ; BEQ
                                     { 0xF1FD, { 0x0D, 0x5D, 0x26 }, 0x205D, 0x201B } };    // MO5 : TST <$5D ; BNE
static bool s_moniteur(lien_t *l, int m) { uint8_t v[3]; return s_du_poste(l, 0, MONIT[m].getc, v, 3) && !memcmp(v, MONIT[m].sig, 3); }
// Libere un poste que nous avons derange. S'il preparait un appel, notre consigne a remplace la sienne ; la ROM du boitier a un
// temoin pour cela ($5F59, nul : recommencer), mais elle le remet a 1 en fin de mise en attente et enverrait notre consigne au lieu
// de la sienne. On lui confie donc un crochet de fin d'echange ($5FF1, actif si $5FF3 n'est pas nul) qui le remet a 0.
static bool s_rend(lien_t *l) {
    // Le boitier d'un MO5 est le meme, 16 Ko plus bas ($1F59...).
    uint8_t c[] = { 0x8E, 0x5F, 0x73, 0xBF, 0x5F, 0xF1, 0x7C, 0x5F, 0xF3, 0x39,                             // LDX #crochet ; STX $5FF1 ; INC $5FF3 ; RTS
                    0x7D, 0x5F, 0x59, 0x27, 0x06, 0x7F, 0x5F, 0x59, 0x7F, 0x5F, 0xF3, 0x39 };                   // appele 2 fois, agit a la 2e
    if (!l->ord && !postes[l->p].appels) {          // le Pico a redemarre sans que le poste se represente : quelle machine ?
        if (s_moniteur(l, 0)) l->ord = 2; else if (s_moniteur(l, 1)) l->ord = 1; else return s_libere(l);
        postes[l->p].ord = l->ord;
    }
    if (l->ord == 1) for (size_t i = 0; i < sizeof c; i++) if (c[i] == 0x5F) c[i] = 0x1F;
    s_consigne(l, 2, 0, 0, 0, c, sizeof c); hal_wait(300);
    return s_libere(l);
}
// Affiche un texte (code tache 3) : il voyage dans la consigne elle-meme
static bool c_message(uint8_t p, const char *t) {
    lien_t l; size_t n = strlen(t); bool ok = true;
    if (!s_prend(&l, p)) return false;
    uint16_t a = l.ord == 1 ? 0x1F69 : 0x5F69;
    for (size_t o = 0; o < n && ok; ) {
        uint8_t b[48]; size_t k = F_MIN(n - o, 47);
        memcpy(b, t + o, k); b[k] = 4;
        ok = s_consigne(&l, 3, k, 0, a, b, k + 1);
        hal_wait(5000 + 4000 * k);                  // le poste affiche avant de reecouter la ligne
        o += k;
    }
    return s_rend(&l) && ok;
}
// Propose un programme au langage present dans le poste (diffusion, code $89 / 16)
static bool c_programme(uint8_t p, uint8_t disque, const uint8_t *nom11) {
    char ch[40]; uint8_t h[TETE], b[12]; lien_t l;
    if (f_chemin(disque, nom11, ch) || f_lire_tete(ch, h, NULL) || !s_prend(&l, p)) return false;
    l.appl = f_est_nr(h) ? h[33] : 1;
    b[0] = disque; memcpy(b + 1, nom11, 11);
    s_cta = 16;
    bool ok = s_consigne(&l, 0x89, 0, 0, 0, b, 12);
    s_cta = 0;
    return s_libere(&l) && ok;                      // la liberation declenche la tache $89 : ne rien envoyer entre les deux
}
static bool c_module(uint8_t p, uint8_t disque, const uint8_t *nom11) {
    lien_t l;
    if (!s_src_ouvrir(disque, nom11)) return false;
    if (!s_controle(postes[p].ord)) { s_src_fermer(); return false; }
    // Comme NR33 : pile deplacee dans la page du moniteur, interruptions masquees jusqu'au lancement
    uint8_t z = postes[p].ord == 1 ? 0x20 : 0x60;
    const uint8_t c[] = { 0x34, 0x52, 0x11, 0x8C, z, 0x80, 0x23, 0x06, 0x11, 0x8C, z, 0xCC, 0x23, 0x12, 0x1A, 0xFF, 0xCE, z, 0xAC, 0x86, 0x10,
                          0xAE, 0xE1, 0xAF, 0xC1, 0x4A, 0x26, 0xF9, 0x10, 0xCE, z, 0xAC, 0x1A, 0xFF, 0x35, 0xD2 };
    l.p = 0;
    bool ok = s_prend(&l, p) && s_consigne(&l, 2, 0, 0, 0, c, sizeof c);
    l.force = true;
    if (ok) hal_wait(500);
    s_defaut = 0;
    if (ok && !s_charge0(&l)) { ok = false; if (s_defaut) s_libere(&l); }
    s_src_fermer();
    return ok;
}
// Suite d'actions dans un poste : 'X' n code... execute (48 octets au plus) ; 'L' page adresse(2) longueur(2) lit
static int c_script(uint8_t p, const uint8_t *s, uint32_t ns, uint8_t *b, uint32_t max) {
    lien_t l; uint32_t o = 0; bool ok = true;
    if (!s_prend(&l, p)) return -1;
    for (uint32_t i = 0; i < ns && ok; ) {
        if (s[i] == 'X' && i + 2 + s[i + 1] <= ns && s[i + 1] <= 48) { ok = s_consigne(&l, 2, 0, 0, 0, s + i + 2, s[i + 1]); hal_wait(300); i += 2 + s[i + 1]; }
        else if (s[i] == 'L' && i + 6 <= ns) {
            uint32_t a = s_mot(s + i + 2), n = s_mot(s + i + 4);
            if (o + n > max) break;
            for (uint32_t f = 0; f < n && ok; ) { uint32_t k = F_MIN(n - f, F_MIN(1000, R.bloc)); ok = s_du_poste(&l, s[i + 1], a + f, b + o, k); f += k; o += k; }
            i += 6;
        } else break;
    }
    return s_rend(&l) && ok ? (int)o : -1;
}
// Copie d'ecran : page 1 = forme, page 2 = couleur, 8000 octets chacune. Avec une page, l'adresse part de 0 sur toutes
// les machines : le boitier ajoute lui-meme $4000 sur un TO7 (constate sur TO7/70).
static bool c_ecran(uint8_t p, uint8_t *b) {
    static const uint8_t s[] = { 'L', 1, 0, 0, 0x1F, 0x40, 'L', 2, 0, 0, 0x1F, 0x40 };
    return c_script(p, s, sizeof s, b, 16000) == 16000;
}

static void v_parti(uint8_t p) { v_poste[p] = false; i_clore(p); f_quitte(p); f_com[p][0] = 0xFF; postes[p].etat = P_ABSENT; postes[p].appels = 0; hal_evt(S_PARTI, p, 0, 0, ""); }

// Un poste qu'on eteint ne previent pas : ceux qui se taisent sont appeles de temps en temps, seulement si la page est ouverte
static bool s_presence(uint32_t ms) {
    static uint32_t dern[32]; static uint8_t manque[32]; static int p;
    p = p % 31 + 1;
    volatile poste_t *P = &postes[p];
    if (P->etat == P_ABSENT && !P->appels) return false;
    if (v_poste[p]) {                               // sa page fait signe toutes les 5 s
        if (ms - P->vu_ms < 20000) return false;
        v_parti(p);
        return false;
    }
    uint32_t t = ms - P->vu_ms < ms - dern[p] ? P->vu_ms : dern[p];
    if (ms - t < (P->etat == P_ABSENT ? 60000 : manque[p] ? 4000 : 15000)) return false;
    lien_t l; bool la;
    dern[p] = ms; s_muet = true;
    if ((la = s_prend_n(&l, p, 4))) { s_rend(&l); manque[p] = 0; }
    s_muet = false;
    if (!la && P->etat != P_ABSENT && ++manque[p] >= 4) { P->etat = P_ABSENT; manque[p] = 0; hal_evt(S_PARTI, p, 0, 0, ""); }
    return true;
}

// ---- prise en main : clavier et ecran (moniteurs du TO7/70 et du MO5) ----
// TO7/70, $6294 : crochet du BASIC
// appele a chaque instruction, detourne un instant vers $0542 (traitement de CNT-C) pour arreter un programme.
static bool t_x(lien_t *l, const uint8_t *c, size_t n) { bool ok = s_consigne(l, 2, 0, 0, 0, c, n); hal_wait(300); return ok; }
static const moniteur_t *t_m;                        // moniteur du poste ouvert
static int t_ouvre(lien_t *l, uint8_t p) {          // 0, -1 poste muet, E_FONCTION : autre machine
    if (!s_prend(l, p)) return -1;
    if (!t_ok[p]) {
        int m = s_moniteur(l, 0) ? 0 : s_moniteur(l, 1) ? 1 : -1;
        if (m < 0) { uint8_t v; bool lu = s_du_poste(l, 0, MONIT[0].getc, &v, 1); s_rend(l); return lu ? E_FONCTION : -1; }
        t_ok[p] = true;
        if (!postes[p].appels || m) l->ord = postes[p].ord = 2 - m;
    }
    t_m = &MONIT[postes[p].ord == 1];
    return 0;
}
// MO5 : le BASIC relit son texte par la routine $21AC, en RAM. Elle est detournee vers un morceau place dans une zone libre
// ($2326), qui saute a CNT-C ($C4A5) des qu'elle est appelee en debut d'instruction (retour en $DF5C).
static int t_stop5(lien_t *l, uint8_t p) {
    static const uint8_t trappe[] = { 0x34, 0x10, 0xAE, 0x62, 0x8C, 0xDF, 0x5C, 0x35, 0x10, 0x27, 0x09, 0x0C, 0xB4, 0x26, 0x02, 0x0C, 0xB3, 0x7E, 0x21, 0xB2,
                                      0xCC, 0x0C, 0xB4, 0xDD, 0xAC, 0x7E, 0xC4, 0xA5 };
    static const uint8_t pose[] = { 0xCC, 0x7E, 0x23, 0xFD, 0x21, 0xAC, 0x39 }, ote[] = { 0xCC, 0x0C, 0xB4, 0xFD, 0x21, 0xAC, 0x39 };   // 1 seule ecriture ; $21AE reste $26
    static const uint8_t c3[] = { 0x86, 0x03, 0xB7, 0x20, 0x5D, 0x39 }, sain[] = { 0x0C, 0xB4, 0x26, 0x02, 0x0C, 0xB3, 0xB6 }, rom[] = { 0x9D, 0xAC, 0x8D }, brk[] = { 0x0F, 0x79, 0x1A, 0x01 };
    uint8_t v[28], z = 0;
    bool ok = s_du_poste(l, 0, 0x21AC, v, 7), basic = ok && !memcmp(v, sain, 7);
    basic = basic && s_du_poste(l, 0, 0xDF5A, v, 3) && !memcmp(v, rom, 3) && s_du_poste(l, 0, 0xC4A5, v, 4) && !memcmp(v, brk, 4) && s_du_poste(l, 0, 0x2326, v, 28);
    if (basic) for (int i = 0; i < 28; i++) z |= v[i];
    if (basic && (!z || !memcmp(v, trappe, 28)) && s_vers_poste(l, 0, 0x2326, trappe, sizeof trappe)) {
        t_x(l, pose, sizeof pose); s_rend(l);
        hal_wait(60000);
        if (!s_prend(l, p)) return -1;
        ok = s_du_poste(l, 0, 0x21AC, v, 2);
        if (ok && v[0] == 0x0C) return s_rend(l) ? 0 : -1;
        ok = ok && t_x(l, ote, sizeof ote);
    }
    ok = ok && t_x(l, c3, sizeof c3);               // le programme attend une saisie, ou ce n'est pas le BASIC
    return s_rend(l) && ok ? 0 : -1;
}
static int t_stop(uint8_t p) {
    static const uint8_t pose[] = { 0xCC, 0xFF, 0xFE, 0xFD, 0x61, 0x2E, 0xCC, 0x05, 0x42, 0xFD, 0x62, 0x95, 0x86, 0x7E, 0xB7, 0x62, 0x94, 0x39 };
    uint8_t ote[] = { 0x86, 0x39, 0xB7, 0x62, 0x94, 0xCC, 0, 0, 0xFD, 0x62, 0x95, 0x39 };
    static const uint8_t c3[] = { 0x86, 0x03, 0xB7, 0x60, 0x72, 0x39 };
    lien_t l; uint8_t v[4]; int e = t_ouvre(&l, p);
    if (e) return e;
    if (t_m == &MONIT[1]) return t_stop5(&l, p);
    bool ok = s_du_poste(&l, 0, 0x0542, v, 4), basic = ok && v[0] == 0x0F && v[1] == 0x9C && v[2] == 0x1A && v[3] == 0x01;
    ok = ok && s_du_poste(&l, 0, 0x6294, v, 3); basic = basic && v[0] == 0x39;
    ote[6] = v[1]; ote[7] = v[2];                   // le crochet est remis exactement dans son etat
    ok = ok && s_du_poste(&l, 0, 0x612E, v, 2);     // ligne d'arret (CONT) : temoin mis a $FFFE
    if (basic && ok) {
        const uint8_t rend[] = { 0xCC, v[0], v[1], 0xFD, 0x61, 0x2E, 0x39 };
        t_x(&l, pose, sizeof pose); s_rend(&l);
        hal_wait(60000);
        for (int k = 0; k < 5; k++) if (s_prend(&l, p)) { if (t_x(&l, ote, sizeof ote)) break; s_rend(&l); }
        ok = s_du_poste(&l, 0, 0x612E, v, 2);
        if (ok && !(v[0] == 0xFF && v[1] == 0xFE)) return s_rend(&l) ? 0 : -1;
        ok = ok && t_x(&l, rend, sizeof rend);
    }
    ok = ok && t_x(&l, c3, sizeof c3);              // le programme attend une saisie, ou ce n'est pas le BASIC
    return s_rend(&l) && ok ? 0 : -1;
}
// Tape les touches (une par contact, le poste doit reprendre la main pour la lire) puis lit les lignes demandees.
// Reponse : touches prises, ligne du curseur, 0, 0, masque (4 octets), puis 320 octets de forme et 320 de couleur par ligne
static int t_tele(uint8_t p, const uint8_t *k, uint32_t nk, uint32_t lignes, bool curseur, uint8_t *b, uint32_t *len) {
    static uint8_t apres[32];                       // MO5 : les touches qui suivent ENTREE se perdent si la ligne n'est pas encore traitee
    lien_t l; uint32_t pris = 0; int e; uint8_t v;
    if (apres[p]) { apres[p]--; nk = 0; }
    for (int t = 0; pris < nk && t < 14 && !apres[p]; t++) {
        if ((e = t_ouvre(&l, p))) return e;
        bool ok = s_du_poste(&l, 0, t_m->car, &v, 1);
        const uint8_t c[] = { 0x86, k[pris], 0xB7, t_m->car >> 8, t_m->car, 0x39 };
        if (ok && !v && t_x(&l, c, sizeof c) && k[pris++] == 13 && t_m == &MONIT[1]) apres[p] = 2;
        s_rend(&l);
        hal_wait(14000);
    }
    if ((e = t_ouvre(&l, p))) return e;
    if (!s_du_poste(&l, 0, t_m->lig, &v, 1)) { s_rend(&l); return -1; }
    if (curseur && v < 25) lignes |= 1u << v;
    lignes &= 0x1FFFFFF;
    uint8_t *o = b + 8; bool ok = true;
    for (int i = 0; i < 25 && ok; ) {
        if (!(lignes >> i & 1)) { i++; continue; }
        int n = 1; while (n < 3 && i + n < 25 && (lignes >> (i + n) & 1)) n++;
        static uint8_t f[960], c[960];
        ok = s_du_poste(&l, 1, 320 * i, f, 320 * n) && s_du_poste(&l, 2, 320 * i, c, 320 * n);
        for (int j = 0; j < n; j++) { memcpy(o, f + 320 * j, 320); memcpy(o + 320, c + 320 * j, 320); o += 640; }
        i += n;
    }
    if (!s_rend(&l) || !ok) return -1;
    b[0] = pris; b[1] = v; b[2] = b[3] = 0; b[4] = lignes >> 24; b[5] = lignes >> 16; b[6] = lignes >> 8; b[7] = lignes;
    *len = o - b;
    return 0;
}

// ---- travaux demandes par la page web, executes entre deux echanges ----
#include "net.h"
typedef struct { uint8_t op, n; char a[40], b[40]; const struct lfs_config *fs; uint8_t *buf; uint32_t max, len, pos; int res; } travail_t;     // res : 0, code nanoreseau, ou -1

static bool j_disque_ok(const char *d) { if (!*d || strlen(d) >= NOM_DISQUE || *d == '.') return false; for (; *d; d++) if (!f_car(*d) && *d != ' ') return false; return true; }
static int j_chemin(const char *d, const char *n, char *ch) {
    uint8_t e[11];
    if (!j_disque_ok(d) || strlen(n) > 12) return E_SYNTAXE;
    f_eclate(n, e);
    return f_nom(e, ch + sprintf(ch, "%s/", d));
}
static int j_liste(travail_t *j) {
    char *o = (char *)j->buf; uint32_t l = 0, m = j->max - 260; lfs_dir_t r, d; struct lfs_info i, k; bool v = false, w;
    l += sprintf(o, "{\"libre\":%lu,\"total\":%lu,\"montage\":[", (unsigned long)f_libre_ko(&fs), (unsigned long)(fs.block_count * (fs.cfg->block_size / 1024)));
    for (int x = 0; x < NB_DISQUES; x++) l += sprintf(o + l, "%s\"%s\"", x ? "," : "", f_mont[x]);
    l += sprintf(o + l, "],\"temp\":%d,\"ouverts\":[", f_temp[0]);
    for (int x = 0; x < NB_OUVERTS; x++) if (f_ouv[x].used) { l += sprintf(o + l, "%s[\"%s\",%d,%d]", v ? "," : "", f_ouv[x].ch, f_ouv[x].poste, f_ouv[x].ecr); v = true; }
    v = false;
    l += sprintf(o + l, "],\"ext\":{\"type\":%d,\"etat\":%d,\"libre\":%lu,\"total\":%lu,\"masques\":%d},\"disques\":[", R.ext, f_ext, f_ext == X_PRET ? (unsigned long)f_libre_ko(&fs2) : 0,
                 (unsigned long)(f_ext == X_PRET ? fs2.block_count * (fs2.cfg->block_size / 1024) : hal_ext_ko()), f_masques);
    for (int x = 0; x < 1 + (f_ext == X_PRET); x++) { lfs_t *V = x ? &fs2 : &fs;
    if (lfs_dir_open(V, &r, "/") < 0) return E_DISQUE_ERR;
    while (lfs_dir_read(V, &r, &i) > 0 && l < m) {
        if (i.type != LFS_TYPE_DIR || i.name[0] == '.' || strlen(i.name) > 16 || f_vol(i.name) != V) continue;
        l += sprintf(o + l, "%s{\"nom\":\"%.16s\",\"ext\":%d,\"f\":[", v ? "," : "", i.name, x); v = true; w = false;
        if (lfs_dir_open(V, &d, i.name) >= 0) {
            while (lfs_dir_read(V, &d, &k) > 0 && l < m) {
                if (k.type != LFS_TYPE_REG) continue;
                char ch[40]; uint8_t h[TETE]; snprintf(ch, sizeof ch, "%.16s/%.12s", i.name, k.name);
                bool nr = !f_lire_tete(ch, h, NULL) && f_est_nr(h);
                l += sprintf(o + l, "%s[\"%.12s\",%lu,%d,%d,%d,\"%02d/%02d/%02d\",%d,%d,%d]", w ? "," : "", k.name, (unsigned long)(nr ? f_long(h, k.size) : k.size),
                             nr ? h[17] : -1, nr ? h[18] != 0 : 1, nr ? h[33] : 0, nr ? h[31] % 100 : 0, nr ? h[30] % 100 : 0, nr ? h[29] % 100 : 0, nr ? h[32] : 9,
                             nr && h[22] == 1 && !memcmp(h + 8, "        ", 8), nr && h[23] == 0xFF);
                w = true;
            }
            lfs_dir_close(V, &d);
        }
        l += sprintf(o + l, "]}");
    }
    lfs_dir_close(V, &r); }
    j->len = l + sprintf(o + l, "]}");
    return 0;
}
static int j_lire(travail_t *j, const char *ch) {
    lfs_file_t f; int e = f_open1(&f, ch, LFS_O_RDONLY);
    if (e < 0) return f_err(e);
    lfs_file_seek(V_DE(&f), &f, F_MIN(j->pos, lfs_file_size(V_DE(&f), &f)), LFS_SEEK_SET);        // gros fichiers : par morceaux
    int n = lfs_file_read(V_DE(&f), &f, j->buf, j->max);
    lfs_file_close(V_DE(&f), &f);
    j->len = n < 0 ? 0 : n;
    return f_err(n);
}
// Deplace une disquette entre le Pico et l'extension, un fichier par appel. La copie se fait dans ".dep", renommee une fois
// complete et relue ; l'original n'est efface qu'ensuite. len : fichiers restants. n = 1 : premier appel.
static bool j_pareils(lfs_t *A, const char *a, lfs_t *B, const char *b) {
    static uint8_t ta[512], tb[512], u[256], w[256]; struct lfs_file_config ca = { .buffer = ta }, cb = { .buffer = tb }; lfs_file_t x, y; int n, m; bool ok = true;
    if (lfs_file_opencfg(A, &x, a, LFS_O_RDONLY, &ca) < 0) return false;
    if (lfs_file_opencfg(B, &y, b, LFS_O_RDONLY, &cb) < 0) { lfs_file_close(A, &x); return false; }
    do { n = lfs_file_read(A, &x, u, 256); m = lfs_file_read(B, &y, w, 256); ok = n >= 0 && n == m && !memcmp(u, w, n); } while (ok && n);
    lfs_file_close(A, &x); lfs_file_close(B, &y);
    return ok;
}
static int j_copie(lfs_t *S, const char *a, lfs_t *D, const char *b) {         // et relit
    static uint8_t ta[512], tb[512], t[512]; struct lfs_file_config ca = { .buffer = ta }, cb = { .buffer = tb }; lfs_file_t x, y; int n = 0, e;
    if ((e = lfs_file_opencfg(S, &x, a, LFS_O_RDONLY, &ca)) < 0) return e;
    if ((e = lfs_file_opencfg(D, &y, b, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC, &cb)) < 0) { lfs_file_close(S, &x); return e; }
    while ((n = lfs_file_read(S, &x, t, sizeof t)) > 0) if ((e = lfs_file_write(D, &y, t, n)) < 0) break; else e = 0;
    lfs_file_close(S, &x); int f = lfs_file_close(D, &y);
    if (e >= 0) e = n < 0 ? n : f;
    return e < 0 ? e : j_pareils(S, a, D, b) ? 0 : LFS_ERR_IO;
}
static void j_vide(lfs_t *v, const char *d) {
    for (;;) {
        lfs_dir_t r; struct lfs_info i; char ch[40]; bool un = false;
        if (lfs_dir_open(v, &r, d) < 0) return;
        while (lfs_dir_read(v, &r, &i) > 0) if (i.type == LFS_TYPE_REG) { snprintf(ch, sizeof ch, "%.16s/%.12s", d, i.name); un = true; break; }
        lfs_dir_close(v, &r);
        if (!un || lfs_remove(v, ch) < 0) { lfs_remove(v, d); return; }
    }
}
static int j_deplace(travail_t *j) {
    lfs_dir_t r; struct lfs_info i, k; char a[40], b[40]; int reste = 0, e = 0; bool fait = false;
    if (!j_disque_ok(j->a) || f_ext != X_PRET) return E_DISQUE;
    lfs_t *S = f_vol(j->a), *D = S == &fs ? &fs2 : &fs;
    for (int x = 0; x < NB_OUVERTS; x++) if (f_ouv[x].used && !strncmp(f_ouv[x].ch, j->a, strlen(j->a)) && f_ouv[x].ch[strlen(j->a)] == '/') return E_OUVERT;
    if (j->n) { j_vide(S, ".del"); j_vide(D, ".del"); j_vide(D, ".dep"); if ((e = lfs_mkdir(D, ".dep")) < 0) return f_err(e); }
    if ((e = lfs_dir_open(S, &r, j->a)) < 0) return f_err(e);
    while (!e && lfs_dir_read(S, &r, &i) > 0) {
        if (i.type != LFS_TYPE_REG) continue;
        snprintf(a, sizeof a, "%.16s/%.12s", j->a, i.name); snprintf(b, sizeof b, ".dep/%.12s", i.name);
        if (lfs_stat(D, b, &k) >= 0 && k.size == i.size) continue;
        if (fait) { reste++; continue; }
        e = j_copie(S, a, D, b);
        fait = true;
    }
    lfs_dir_close(S, &r);
    if (e < 0) { j_vide(D, ".dep"); return f_err(e); }
    j->buf[0] = reste >> 8; j->buf[1] = reste; j->len = 2;
    if (fait || reste) { if (!reste) j->buf[1] = 1; return 0; }       // encore un appel pour conclure
    if ((e = lfs_rename(D, ".dep", j->a)) < 0 || (e = lfs_rename(S, j->a, ".del")) < 0) return f_err(e);     // deux copies entieres, puis une seule
    j_vide(S, ".del");
    f_ext_lit();
    return 0;
}
#include "archives.h"
static int j_faire(travail_t *j) {
    char ch[40], ch2[40]; int e; uint8_t n11[11]; struct lfs_info i;
    if (j->op == J_FORMATE) { if (!fs_ok) { f_formate(j->fs); f_init(j->fs); } return fs_ok ? 0 : E_DISQUE_ERR; }
    if (!fs_ok && j->op != J_MESSAGE && j->op != J_ECRAN && j->op != J_TELE && j->op != J_STOP && j->op != J_SCRIPT && j->op != J_TABLEAU) return E_DISQUE_ERR;
    switch (j->op) {
        case J_LISTE: return j_liste(j);
        case J_LIRE: return (e = j_chemin(j->a, j->b, ch)) ? e : j_lire(j, ch);
        case J_ECRIRE: {                            // buf contient deja l'en-tete reseau
            if ((e = j_chemin(j->a, j->b, ch)) || (e = f_occupe(ch))) return e;
            lfs_file_t f; bool neuf = lfs_stat(f_vol(ch), ch, &i) < 0;
            if (j->pos && (neuf || i.size != j->pos)) return E_PARAM;
            if ((e = f_open1(&f, ch, LFS_O_WRONLY | (j->pos ? LFS_O_APPEND : LFS_O_CREAT | LFS_O_TRUNC))) < 0) return f_err(e);
            e = lfs_file_write(V_DE(&f), &f, j->buf, j->len);
            int e2 = lfs_file_close(V_DE(&f), &f);
            if (e < 0 || e2 < 0) { if (neuf || j->pos) lfs_remove(f_vol(ch), ch); return f_err(e < 0 ? e : e2); }     // sinon l'ancien fichier est intact
            return 0;
        }
        case J_SUPPR: return (e = j_chemin(j->a, j->b, ch)) || (e = f_occupe(ch)) ? e : f_err(lfs_remove(f_vol(ch), ch));
        case J_RENOMME:
            if ((e = j_chemin(j->a, j->b, ch)) || (e = j_chemin(j->a, (char *)j->buf, ch2)) || (e = f_occupe(ch))) return e;
            return lfs_stat(f_vol(ch2), ch2, &i) >= 0 ? E_EXISTE : f_err(lfs_rename(f_vol(ch), ch, ch2));
        case J_DISQUE: {                            // n : 1 sur l'extension
            if (!j_disque_ok(j->a)) return E_SYNTAXE;
            lfs_t *V = j->n ? &fs2 : &fs;
            if (j->n && f_ext != X_PRET) return E_DISQUE;
            if (lfs_stat(f_vol(j->a), j->a, &i) >= 0) return E_EXISTE;
            e = f_err(lfs_mkdir(V, j->a)); f_ext_lit();
            return e;
        }
        case J_EXT_MONTE: hal_ext_monte(); return f_ext == X_PRET ? 0 : f_ext == X_VIERGE ? E_DISQUE_ERR : E_DISQUE;
        case J_EXT_FORMATE: return hal_ext_formate();
        case J_DEPLACE: return j_deplace(j);
        case J_HISTO: {
            a_hist(true); j->len = 0;
            lfs_file_t f;
            if (f_open1(&f, ".hist", LFS_O_RDONLY) < 0) return 0;
            int n = lfs_file_read(&fs, &f, j->buf, j->max); lfs_file_close(&fs, &f);
            j->len = n < 0 ? 0 : n;
            return f_err(n);
        }
        case J_SV_LISTE: j->len = sv_liste((char *)j->buf, j->max); return 0;
        case J_SV_LANCE: return sv.etat == SV_EN_COURS ? 0 : sv_lance();
        case J_SV_JETE: if (f_ext != X_PRET || !sv_est(j->a)) return E_PARAM; sv_efface(j->a); return 0;
        case J_SV_REND: {                           // buf : dernier fichier rendu, rendu a jour ; vide a la fin
            char f[17]; j->buf[j->len < 12 ? j->len : 12] = 0; strcpy(f, (char *)j->buf);
            if (!j_disque_ok(j->b)) return E_SYNTAXE;
            if ((e = sv_rend(j->a, j->b, f))) return e;
            strcpy((char *)j->buf, f); j->len = strlen(f);
            return 0;
        }
        case J_OTE_DISQUE: {
            if (!j_disque_ok(j->a)) return E_SYNTAXE;
            for (int x = 0; x < NB_DISQUES; x++) if (!strcmp(f_mont[x], j->a)) return E_OUVERT;     // encore dans un lecteur
            for (;;) {
                lfs_dir_t d; bool un = false;
                lfs_t *V = f_vol(j->a);
                if ((e = lfs_dir_open(V, &d, j->a)) < 0) return f_err(e);
                while (lfs_dir_read(V, &d, &i) > 0) if (i.type == LFS_TYPE_REG) { snprintf(ch, sizeof ch, "%.16s/%.12s", j->a, i.name); un = true; break; }
                lfs_dir_close(V, &d);
                if (!un) { e = f_err(lfs_remove(V, j->a)); f_ext_lit(); return e; }
                if ((e = lfs_remove(f_vol(ch), ch)) < 0) return f_err(e);
            }
        }
        case J_MONTE: {
            if (j->n >= NB_DISQUES || (*j->a && (!j_disque_ok(j->a) || lfs_stat(f_vol(j->a), j->a, &i) < 0))) return E_DISQUE;
            size_t l = strlen(f_mont[j->n]);
            for (int x = 0; x < NB_OUVERTS; x++) if (f_ouv[x].used && l && !strncmp(f_ouv[x].ch, f_mont[j->n], l) && f_ouv[x].ch[l] == '/') return E_OUVERT;
            memset(f_mont[j->n], 0, NOM_DISQUE); strcpy(f_mont[j->n], j->a);
            f_montage_ecrire();
            return 0;
        }
        case J_IMP_LISTE: {
            char *o = (char *)j->buf; uint32_t l = sprintf(o, "["); lfs_dir_t d; uint8_t h[IMP_TETE]; lfs_file_t f;
            if (lfs_dir_open(&fs, &d, ".imp") >= 0) {
                while (lfs_dir_read(&fs, &d, &i) > 0 && l < j->max - 120) {
                    if (i.type != LFS_TYPE_REG) continue;
                    snprintf(ch, sizeof ch, ".imp/%.12s", i.name);
                    if (f_open1(&f, ch, LFS_O_RDONLY) < 0) continue;
                    lfs_file_read(V_DE(&f), &f, h, sizeof h); lfs_file_close(V_DE(&f), &f);
                    l += sprintf(o + l, "%s[\"%s\",%lu,%d,%d,\"%02d/%02d/%02d %02d:%02d\",%d,%d]", l > 1 ? "," : "", i.name, (unsigned long)i.size - IMP_TETE, h[3], h[0], h[4], h[5], h[6], h[7], h[8], h[1], h[10] ? 1 + h[2] : 0);     // 0 : en cours, sinon 1 + imprimante (7 champs : relais.py les compte)
                }
                lfs_dir_close(&fs, &d);
            }
            j->len = l + sprintf(o + l, "]");
            return 0;
        }
        case J_IMP_LIRE: case J_IMP_SUPPR:
            f_eclate(j->a, n11);
            if (strlen(j->a) > 12 || (e = f_nom(n11, ch + sprintf(ch, ".imp/")))) return E_SYNTAXE;
            return j->op == J_IMP_LIRE ? j_lire(j, ch) : i_oter(ch);
        case J_MESSAGE: e = c_message(j->n, (char *)j->buf) ? 0 : -1; if (!e) hal_evt(S_MESSAGE, j->n, 1, 0, (char *)j->buf); return e;
        case J_PROGRAMME: case J_MODULE: {
            int d = 0; for (int x = 0; x < NB_DISQUES; x++) if (!strcmp(f_mont[x], j->a)) d = x + 1;
            if (!d) return E_DISQUE;
            f_eclate(j->b, n11);
            hal_evt(S_DIFFUSE, j->n, 0, 0, j->b);
            return (j->op == J_PROGRAMME ? c_programme(j->n, d, n11) : c_module(j->n, d, n11)) ? 0 : -1;
        }
        case J_ECRAN: j->len = 16000; e = c_ecran(j->n, j->buf) ? 0 : -1; hal_evt(e ? S_ECHEC : S_ECRAN, j->n, 0, 0, e ? "copie d'ecran" : ""); return e;
        case J_SCRIPT: { static uint8_t sc[256]; uint32_t n = F_MIN(j->len, sizeof sc); memcpy(sc, j->buf, n); e = c_script(j->n, sc, n, j->buf, j->max); j->len = e < 0 ? 0 : e; return e < 0 ? -1 : 0; }
        case J_TELE: {                              // a : masque des lignes, b : "1" pour ajouter celle du curseur
            uint8_t k[64]; uint32_t n = F_MIN(j->len, sizeof k); memcpy(k, j->buf, n);
            s_muet = true; e = t_tele(j->n, k, n, strtoul(j->a, NULL, 10), j->b[0] == '1', j->buf, &j->len); s_muet = false;
            return e;
        }
        case J_POSTE:                               // poste emule : sans donnees, simple signe de vie
            if (j->a[0]) { if (v_poste[j->n & 31]) v_parti(j->n); return 0; }
            if (!j->len) return v_poste[j->n & 31] ? 0 : E_ABSENT;
            return v_appel(j->n, j->buf, j->len, F_MIN(j->max, 65536u), &j->len);
        case J_MODE: for (int x = 0; x < 32; x++) f_temp[x] = j->n; return 0;
        case J_PROTEGE: {
            uint8_t h[TETE]; lfs_file_t f;
            if ((e = j_chemin(j->a, j->b, ch)) || (e = f_occupe(ch)) || (e = f_lire_tete(ch, h, NULL))) return e;
            if (!f_est_nr(h)) return E_SANS_ENTETE;
            h[23] = j->n ? 0xFF : 0;
            if ((e = f_open1(&f, ch, LFS_O_RDWR)) < 0) return f_err(e);
            e = lfs_file_write(V_DE(&f), &f, h, TETE);
            int e2 = lfs_file_close(V_DE(&f), &f);
            return f_err(e < 0 ? e : e2);
        }
        case J_IMPRIME: {                           // n : mode, buf : exemplaires, imprimante
            uint8_t nl; const uint8_t at[4] = { j->buf[0], 1, j->buf[1], j->n };
            if ((e = j_chemin(j->a, j->b, ch)) || (e = f_ouvrir(ch, 0, false, &nl))) return e;
            ouvert_t *o = &f_ouv[nl - 1];
            for (uint32_t q = 0; q < o->len && !e; q += S_BLOC) { uint32_t k = F_MIN(o->len - q, S_BLOC); f_lire(o, q, s_blk, k); e = i_ajoute(0, at, 0, s_blk, k); }
            f_fermer(o); i_clore(0);
            return e;
        }
        case J_STOP: return t_stop(j->n);
        case J_TABLEAU: memset(f_com[0] + 2, 0, 30); strncpy((char *)f_com[0] + 2, (char *)j->buf, 29); return 0;
    }
    return E_FONCTION;
}
