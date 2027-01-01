// Fonctions offertes aux postes : fichiers (SYSFIC, 9) et imprimante (SPOOL, 11)
#pragma once
#include <stdlib.h>
// ---- impressions : .imp/IMPxx.yy, precedees de 16 octets d'attributs ----
#define IMP_TETE 16                 // mode, exemplaires, imprimante, poste, jma hm, application, clos
static uint8_t i_ouvert[32];        // numero du listing en cours de chaque poste, 0 : aucun
static uint8_t i_num;
static char i_ch[24];
static const char *i_chemin(uint8_t num, uint8_t p) { sprintf(i_ch, ".imp/IMP%02u.%02u", num % 100, p); return i_ch; }
static int i_clore(uint8_t p) {
    lfs_file_t f; uint8_t h[IMP_TETE];
    if (!i_ouvert[p]) return 0;
    const char *ch = i_chemin(i_ouvert[p], p);
    i_ouvert[p] = 0;
    int e = f_open1(&f, ch, LFS_O_RDWR);
    if (e < 0) return f_err(e);
    lfs_file_read(V_DE(&f), &f, h, sizeof h); h[10] = 1;
    lfs_file_seek(V_DE(&f), &f, 0, LFS_SEEK_SET); lfs_file_write(V_DE(&f), &f, h, sizeof h);
    uint32_t t = lfs_file_size(V_DE(&f), &f) - IMP_TETE;
    e = lfs_file_close(V_DE(&f), &f);
    hal_evt(S_LISTING, p, t, h[0], ch + 5);
    return f_err(e);
}
static int i_oter(const char *ch) {                         // ch : .imp/IMPxx.yy ; un listing en cours est abandonne
    int p = atoi(ch + 11);
    if (p >= 0 && p < 32 && i_ouvert[p] && !strcmp(i_chemin(i_ouvert[p], p), ch)) i_ouvert[p] = 0;
    return f_err(lfs_remove(f_vol(ch), ch));
}
static int i_ajoute(uint8_t p, const uint8_t *at, uint8_t appl, const uint8_t *d, uint32_t n) {     // at : exemplaires, -, imprimante, mode
    lfs_file_t f; int e; struct lfs_info inf;
    if (!i_ouvert[p]) {
        for (int k = 0; k < 99; k++) { i_num = i_num % 99 + 1; if (lfs_stat(&fs, i_chemin(i_num, p), &inf) < 0) break; }
        uint8_t t[7]; hal_heure(t);
        uint8_t h[IMP_TETE] = { at[3], at[0] ? at[0] : 1, at[2], p, t[0], t[1], t[2], t[3], t[4], appl };
        if ((e = f_open1(&f, i_chemin(i_num, p), LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC)) < 0) return f_err(e);
        e = lfs_file_write(V_DE(&f), &f, h, sizeof h);
        int e2 = lfs_file_close(V_DE(&f), &f);
        if (e < 0 || e2 < 0) return f_err(e < 0 ? e : e2);
        i_ouvert[p] = i_num;
    }
    if (!n) return 0;
    if ((e = f_open1(&f, i_chemin(i_ouvert[p], p), LFS_O_WRONLY | LFS_O_APPEND)) < 0) return f_err(e);
    e = lfs_file_write(V_DE(&f), &f, d, n);
    int e2 = lfs_file_close(V_DE(&f), &f);
    return f_err(e < 0 ? e : e2);
}
static uint16_t i_pos[32];
static int i_liste(uint8_t p, uint8_t filtre, bool debut, uint8_t *b, int max, bool *fin) {     // descripteurs de 21 octets
    lfs_dir_t d; struct lfs_info i; int n = 0, k = 0; uint8_t h[IMP_TETE]; lfs_file_t f; char ch[24];
    if (debut) i_pos[p] = 0;
    *fin = true;
    if (lfs_dir_open(&fs, &d, ".imp") < 0) return 0;
    while (lfs_dir_read(&fs, &d, &i) > 0) {
        if (i.type != LFS_TYPE_REG) continue;
        if (k++ < i_pos[p]) continue;
        snprintf(ch, sizeof ch, ".imp/%.12s", i.name);
        if (f_open1(&f, ch, LFS_O_RDONLY) < 0) continue;
        lfs_file_read(V_DE(&f), &f, h, sizeof h); lfs_file_close(V_DE(&f), &f);
        if (!h[10] || (filtre && h[3] != filtre)) continue;
        if (n == max) { *fin = false; break; }
        uint8_t *e = b + 21 * n++; uint32_t t = i.size - IMP_TETE;
        memset(e, 0, 21); e[0] = h[3]; e[1] = 1; f_eclate(i.name, e + 2);
        e[13] = t >> 16; e[14] = t >> 8; e[15] = t; e[16] = h[1]; e[17] = h[9]; e[18] = h[2]; e[19] = h[0]; e[20] = 2;
        i_pos[p] = k;
    }
    lfs_dir_close(&fs, &d);
    return n;
}

static uint16_t s_mot(const uint8_t *p) { return p[0] << 8 | p[1]; }
static void s_service(lien_t *l, uint8_t ctr, uint8_t cta) {
    const uint8_t *c = l->cons, p = l->p;
    uint16_t nb = s_mot(c + 2), adr = s_mot(c + 5);
    uint8_t page = c[4], cr[12] = { 0 }; int ncr = 1, e = 0; char ch[40], ch2[40]; ouvert_t *o; bool fin;
#define FINI(code) do { cr[0] = (code); s_compte_rendu_n(l, cr, ncr); return; } while (0)
#define CHEMIN(o_, d_) do { if ((e = f_chemin(c[d_], c + (d_) + 1, o_))) FINI(e); } while (0)
    if (!fs_ok && !(ctr == 9 && (cta == 32 || cta == 56 || cta == 49))) FINI(E_DISQUE_ERR);
    if (ctr == 9) switch (cta) {
        case 32: hal_heure(cr + 1); ncr = 8; FINI(0);
        case 33: {                                  // identification
            uint8_t id[8]; bool vide = true, blanc = false;
            for (int i = 0; i < 8; i++) {
                uint8_t k = c[9 + i]; if (!k) k = ' ';
                if (k >= 'a' && k <= 'z') k -= 32;
                bool al = k >= 'A' && k <= 'Z', nu = (k >= '0' && k <= '9') || k == '$';
                if (k == ' ') blanc = true; else if (blanc || !(al || (i && nu))) FINI(E_IDENT); else vide = false;
                id[i] = k;
            }
            if (!vide) for (int i = 1; i < 32; i++) if (i != p && !memcmp(f_ident[i], id, 8)) FINI(E_IDENT_PRISE);
            memcpy(f_ident[p], id, 8);
            FINI(0);
        }
        case 34: case 35: {                         // catalogue
            uint8_t d = c[9];
            if (!d || d > NB_DISQUES || !f_mont[d - 1][0]) FINI(E_DISQUE);
            if (nb < 17) FINI(E_BUFFER);
            int max = F_MIN(nb, S_BLOC) / 17, tot = 0;
            do {
                int n = f_catalogue(p, d, c + 10, cta == 34 && !tot, s_blk, F_MIN(max, nb / 17 - tot), &fin);
                if (n && !s_vers_poste(l, page, adr + 17 * tot, s_blk, 17 * n)) { s_echec(l, "catalogue"); return; }
                tot += n;
            } while (!fin && tot < nb / 17);
            cr[1] = tot >> 8; cr[2] = tot; cr[3] = 1; ncr = 4;
            FINI(fin ? (cta == 34 && !tot ? E_ABSENT : E_FINCAT) : 0);
        }
        case 39: CHEMIN(ch, 9);                     // creation, puis ouverture en ecriture
            if ((e = f_reserve(ch, p)) || (e = f_creer(ch, p, c[21], c[22], l->ord, l->appl))) FINI(e);
            cta = 37; goto ouvre;
        case 36: case 37: CHEMIN(ch, 9);
        ouvre:
            if ((e = f_ouvrir(ch, p, cta == 37, cr + 1))) { cr[1] = 0; FINI(e); }
            o = &f_ouv[cr[1] - 1];
            cr[2] = o->type; cr[3] = o->mode; cr[4] = o->len >> 16; cr[5] = o->len >> 8; cr[6] = o->len; ncr = 7;
            FINI(0);
        case 40: case 41: {                         // lecture, ecriture
            if (!(o = f_num(c[9], p))) FINI(E_NL);
            if (cta == 41 && !o->ecr) FINI(E_DEJA_LEC);
            uint32_t pos = c[10] << 16 | c[11] << 8 | c[12], tot = nb, fait = 0;
            volatile poste_t *P = &postes[p];
            if (cta == 40) { ncr = 3; tot = pos >= o->len ? 0 : F_MIN(nb, o->len - pos); }
            const char *nm = strrchr(o->ch, '/') + 1;
            for (int i = 0; i < 13; i++) { P->fichier[i] = nm[i]; if (!nm[i]) break; }
            P->total = tot; P->fait = 0; P->etat = P_CHARGE;
            hal_evt(S_DEMANDE, p, ctr, cta, nm);
            while (fait < tot) {
                uint32_t k = F_MIN(tot - fait, S_BLOC);
                if (cta == 40) {
                    if (f_lire(o, pos + fait, s_blk, k) != (int)k) { e = E_DISQUE_ERR; break; }
                    if (!s_vers_poste(l, page, adr + fait, s_blk, k)) { s_echec(l, "lecture de fichier"); return; }
                } else {
                    if (!s_du_poste(l, page, adr + fait, s_blk, k)) { s_echec(l, "ecriture de fichier"); return; }
                    if ((e = f_ecrire(o, pos + fait, s_blk, k))) break;
                }
                fait += k; P->fait = fait;
            }
            if (cta == 40) { cr[1] = fait >> 8; cr[2] = fait; if (!e && pos + fait >= o->len) e = E_FIN; }
            FINI(e);
        }
        case 42:                                    // fermeture ($FF : tous)
            if (c[9] == 0xFF) { for (int i = 0; i < NB_OUVERTS; i++) if (f_ouv[i].used && f_ouv[i].poste == p) { int k = f_fermer(&f_ouv[i]); if (k) e = k; } FINI(e); }
            if (!(o = f_num(c[9], p))) FINI(E_NL);
            FINI(f_fermer(o));
        case 43: case 44: {                         // reserver, relacher
            CHEMIN(ch, 9);
            uint8_t h[TETE]; uint32_t t;
            if ((e = f_lire_tete(ch, h, &t)) || (e = f_reserve(ch, p))) FINI(e);
            if (cta == 44) { for (int i = 0; i < NB_RESERVES; i++) if (f_res[i].poste == p && !f_res[i].enr && !strcmp(f_res[i].ch, ch)) f_res[i].poste = 0; FINI(0); }
            if ((e = f_droit(ch, p)) && e != E_SANS_ENTETE && e != E_LECTURE_SEULE) FINI(e);
            if ((e = f_occupe(ch))) FINI(e);
            if (x_partiel(ch)) FINI(E_PARTIEL);
            t = f_est_nr(h) ? f_long(h, t) : t;
            cr[2] = h[17]; cr[3] = h[18]; cr[4] = t >> 16; cr[5] = t >> 8; cr[6] = t; ncr = 7;
            for (int i = 0; i < NB_RESERVES; i++) if (f_res[i].poste == p && !f_res[i].enr && !strcmp(f_res[i].ch, ch)) FINI(0);
            for (int i = 0; i < NB_RESERVES; i++) if (!f_res[i].poste) { f_res[i].poste = p; f_res[i].enr = 0; strcpy(f_res[i].ch, ch); FINI(0); }
            FINI(E_TABLE_FI);
        }
        case 45: CHEMIN(ch, 9);                     // supprimer
            if ((e = f_droit(ch, p)) || (e = f_occupe(ch))) FINI(e);
            FINI(x_partiel(ch) ? E_PARTIEL : f_err(lfs_remove(f_vol(ch), ch)));
        case 46: {                                  // renommer (meme disque)
            CHEMIN(ch, 9);
            if ((e = f_nom(c + 22, ch2 + sprintf(ch2, "%s/", f_mont[c[9] - 1]))) || (e = f_droit(ch, p)) || (e = f_occupe(ch))) FINI(e);
            struct lfs_info i;
            if (lfs_stat(f_vol(ch2), ch2, &i) >= 0) FINI(E_EXISTE);
            FINI(f_err(lfs_rename(f_vol(ch), ch, ch2)));
        }
        case 47: {                                  // copier
            CHEMIN(ch, 9); CHEMIN(ch2, 21);
            struct lfs_info i;
            if (!strcmp(ch, ch2)) FINI(E_EXISTE);
            if ((e = f_reserve(ch, p)) || (e = f_occupe(ch2))) FINI(e);
            if (lfs_stat(f_vol(ch2), ch2, &i) >= 0 && (e = f_droit(ch2, p))) FINI(e);
            FINI(f_copier(ch, ch2, p));
        }
        case 48: {                                  // imprimer des donnees
            uint32_t fait = 0;
            do {
                uint32_t k = F_MIN(nb - fait, S_BLOC);
                if (k && !s_du_poste(l, page, adr + fait, s_blk, k)) { s_echec(l, "impression"); return; }
                if ((e = i_ajoute(p, c + 9, l->appl, s_blk, k))) FINI(e);
                fait += k;
            } while (fait < nb);
            FINI(c[10] ? i_clore(p) : 0);
        }
        case 49: {                                  // etat du systeme : version 3.3, MS-DOS, disques presents
            uint16_t d = 0; for (int i = 0; i < NB_DISQUES; i++) if (f_mont[i][0]) d |= 1 << i;
            cr[1] = 3; cr[2] = 3; cr[3] = 2; cr[4] = d >> 8; cr[5] = d; ncr = 7;
            FINI(0);
        }
        case 51: {
            if (!c[9] || c[9] > NB_DISQUES || !f_mont[c[9] - 1][0]) FINI(E_DISQUE);
            uint32_t k = F_MIN(f_libre_ko(f_vol(f_mont[c[9] - 1])), 65535); cr[1] = k >> 8; cr[2] = k; ncr = 3;
            FINI(0);
        }
        case 52: case 53: {                         // attributs
            if (!(o = f_num(c[9], p))) FINI(E_NL);
            if (!o->entete) FINI(E_SANS_ENTETE);
            if (cta == 53 && !o->ecr) FINI(E_DEJA_LEC);
            lfs_file_seek(V_DE(&o->f), &o->f, 0, LFS_SEEK_SET);
            if (lfs_file_read(V_DE(&o->f), &o->f, s_blk, TETE) != TETE) FINI(E_DISQUE_ERR);
            if (cta == 52) { memset(s_blk + 8, 0, 8); if (!s_vers_poste(l, page, adr, s_blk, F_MIN(nb, TETE))) { s_echec(l, "attributs"); return; } FINI(0); }
            memcpy(s_blk + 80, c + 10, 48);
            lfs_file_seek(V_DE(&o->f), &o->f, 0, LFS_SEEK_SET); o->sale = 1;
            FINI(f_err(lfs_file_write(V_DE(&o->f), &o->f, s_blk, TETE)));
        }
        case 54: if (c[9] && c[9] != 0xFF) FINI(E_PARAM); f_temp[p] = c[9]; FINI(0);
        case 56: i_clore(p); f_quitte(p); f_com[p][0] = l->ord; f_com[p][1] = l->appl; FINI(0);
        case 57:                                    // lire le tableau commun
            if (nb < 1024) FINI(E_PARAM);
            if (!s_vers_poste(l, page, adr, &f_com[0][0], 1024)) { s_echec(l, "messages"); return; }
            FINI(0);
        case 58: {
            memcpy(f_com[p] + 2, c + 9, 30); f_com[p][0] = l->ord; f_com[p][1] = l->appl;
            char t[31]; int n = 30; for (int i = 0; i < 30; i++) t[i] = c[9 + i] >= 32 && c[9 + i] < 127 ? c[9 + i] : ' ';
            while (n && t[n - 1] == ' ') n--;
            t[n] = 0; if (c[9] != 1) hal_evt(S_MESSAGE, p, 0, 0, t);     // commence par 1 : echange entre programmes (jeux), pas un message
            FINI(0);
        }
        case 64: case 65: case 66: case 67: case 68: case 69: case 70: {    // fichiers indexes
            CHEMIN(ch, 9);
            int16_t en = s_mot(c + 21); uint16_t off = s_mot(c + 23); struct lfs_info inf; bool ecr = cta == 64 || cta == 66;
            if (cta == 64 || cta == 66 || cta == 67 || cta == 68) { if (en < 1 || en > 32000) FINI(E_PARAM); }
            if (cta == 65 && (en > 32000 || en < -31999)) FINI(E_PARAM);
            if (en > 0 && cta != 69 && cta != 70 && (e = x_reserve(ch, en, p))) FINI(e);
            if (lfs_stat(f_vol(ch), ch, &inf) < 0 && (cta == 64 || cta == 67)) e = x_creer(ch, p, l->ord, l->appl); else e = x_ouvrir(ch, p, ecr);
            if (e) FINI(e);
            if (cta == 69 || cta == 70) {
                unsigned v = 0;
                if (cta == 69) v = x_suivant(en); else for (unsigned k; (k = x_suivant(v)); ) v = k;
                x_fermer(false); cr[1] = v >> 8; cr[2] = v; ncr = 3; FINI(0);
            }
            if (cta == 67 || cta == 68) {
                bool ex = x_cherche(en) >= 0 || cta == 67;
                x_fermer(false);
                if (!ex) FINI(E_ENR_ABSENT);
                int lib = -1;
                for (int i = 0; i < NB_RESERVES; i++) {
                    if (!f_res[i].poste) { if (lib < 0) lib = i; }
                    else if (f_res[i].poste == p && f_res[i].enr == en && !strcmp(f_res[i].ch, ch)) { if (cta == 68) f_res[i].poste = 0; FINI(0); }
                }
                if (cta == 68) FINI(0);
                if (lib < 0) FINI(E_TABLE_RES);
                f_res[lib].poste = p; f_res[lib].enr = en; strcpy(f_res[lib].ch, ch);
                FINI(0);
            }
            if (cta == 65) {
                unsigned v = en > 0 ? en : x_suivant(-en); int i = v ? x_cherche(v) : -1; uint32_t fait = 0; fin = false;
                ncr = 6;
                if (i >= 0 && en <= 0 && (e = x_reserve(ch, v, p))) { x_fermer(false); FINI(e); }
                if (i < 0) { x_fermer(false); FINI(E_ENR_ABSENT); }
                while (fait < nb && !fin) {
                    int k = x_lire(i, off + fait, s_blk, F_MIN(nb - fait, S_BLOC), &fin);
                    if (k < 0) { e = E_ENR_OFFSET; break; }
                    if (!k) break;
                    if (!s_vers_poste(l, page, adr + fait, s_blk, k)) { x_fermer(false); s_echec(l, "enregistrement"); return; }
                    fait += k;
                }
                x_fermer(false);
                cr[1] = fait >> 8; cr[2] = fait; cr[3] = fin ? 0xFF : 0; cr[4] = v >> 8; cr[5] = v;
                FINI(e);
            }
            int i = x_cherche(en);
            if (cta == 66) {
                if (i < 0) { x_fermer(false); FINI(E_ENR_ABSENT); }
                x_oter(i); bool vide = !x_suivant(0);
                e = x_fermer(true);
                if (vide) lfs_remove(f_vol(ch), ch);
                FINI(e);
            }
            if (!off) {                             // debut d'enregistrement : l'ancien est remplace
                if (i >= 0) x_oter(i);
                i = x_cherche(0); if (i < 0) i = x_cherche(0xFFFF);
                int b = x_bloc();
                if (i < 0 || b < 0) { x_fermer(true); FINI(E_ENR_PLEIN); }
                x_put(x_cat(i), en); x_put(x_cat(i) + 2, b); x_put(x_tab(b), 0x8000);
            } else if (i < 0) { x_fermer(false); FINI(E_ENR_ABSENT); }
            for (uint32_t fait = 0; fait < nb && !e; ) {
                uint32_t k = F_MIN(nb - fait, S_BLOC);
                if (!s_du_poste(l, page, adr + fait, s_blk, k)) { x_fermer(true); s_echec(l, "enregistrement"); return; }
                e = x_ecrire(i, off + fait, s_blk, k);
                fait += k;
            }
            int e2 = x_fermer(true);
            FINI(e ? e : e2);
        }
    }
    if (ctr == 11) switch (cta) {
        case 1: {
            if (nb < 21) FINI(E_BUFFER);
            int n = i_liste(p, c[9], !c[10], s_blk, F_MIN(nb, S_BLOC) / 21, &fin);
            if (n && !s_vers_poste(l, page, adr, s_blk, 21 * n)) { s_echec(l, "file d'impression"); return; }
            cr[1] = n >> 8; cr[2] = n; ncr = 3;
            FINI(fin ? E_FINSPOOL : 0);
        }
        case 2: case 3: {
            if ((e = f_nom(c + 10, ch2))) FINI(e);
            struct lfs_info i; snprintf(ch, sizeof ch, ".imp/%s", ch2);
            if (lfs_stat(f_vol(ch), ch, &i) < 0) FINI(E_ABS_SPOOL);
            if (cta == 3) FINI(i_oter(ch));
            cr[1] = 3; ncr = 2; FINI(0);
        }
        case 4: {                                   // imprimer un fichier existant
            uint8_t nl;
            CHEMIN(ch, 9);
            if ((e = f_ouvrir(ch, p, false, &nl))) FINI(e);
            o = &f_ouv[nl - 1];
            i_clore(p);
            const uint8_t at[4] = { c[21], 1, c[22], c[23] };
            for (uint32_t q = 0; q < o->len && !e; q += S_BLOC) { uint32_t k = F_MIN(o->len - q, S_BLOC); f_lire(o, q, s_blk, k); e = i_ajoute(p, at, l->appl, s_blk, k); }
            f_fermer(o); i_clore(p);
            cr[1] = 2; ncr = 2; FINI(e);
        }
    }
    FINI(E_FONCTION);
}
