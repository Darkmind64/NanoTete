// Travaux de fond, quand la ligne est calme : historique de la liaison et sauvegardes datees sur l'extension.
#pragma once
bool hal_date(uint8_t h[7]);                         // heure locale ; faux si elle n'est pas connue
static uint32_t a_jour(const uint8_t *h) {           // jours depuis 2000, pour comparer deux dates
    int a = h[2], m = h[1]; if (m < 3) { a--; m += 12; }
    return 365 * (a + 1) + (a + 4) / 4 + (153 * (m - 3) + 2) / 5 + h[0];
}
// ---- historique : une ligne de 20 octets par poste et par demi-heure active, dans ".hist" ----
typedef struct { uint32_t quand; uint8_t poste, ord; uint16_t delai; uint32_t essais; uint16_t echo, acquit, lecture, fin; } hist_t;     // quand : jour * 24 + heure
#define HIST_MAX 2400u                               // 48 Ko, puis la moitie la plus ancienne s'efface
static qual_t a_vu[32];
static uint16_t a_ecart(uint32_t v, uint32_t av) { v -= av; return v > 65535 ? 65535 : v; }
static int a_hist_ecrit(const hist_t *l, int n) {
    lfs_file_t f; int e;
    if ((e = f_open1(&f, ".hist", LFS_O_RDWR | LFS_O_CREAT)) < 0) return e;
    uint32_t t = lfs_file_size(&fs, &f) / sizeof *l;
    if (t + n > HIST_MAX) {                          // recopie la moitie recente, puis remplace d'un coup
        lfs_file_t d; uint8_t b[200]; int k;
        if ((e = f_open2(&d, ".hist2", LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC)) >= 0) {
            lfs_file_seek(&fs, &f, (t - HIST_MAX / 2) * sizeof *l, LFS_SEEK_SET);
            while ((k = lfs_file_read(&fs, &f, b, sizeof b)) > 0 && (e = lfs_file_write(&fs, &d, b, k)) >= 0) ;
            int e2 = lfs_file_close(&fs, &d);
            lfs_file_close(&fs, &f);
            if (e < 0 || e2 < 0 || (e = lfs_rename(&fs, ".hist2", ".hist")) < 0) return e < 0 ? e : e2;
            if ((e = f_open1(&f, ".hist", LFS_O_RDWR)) < 0) return e;
        } else { lfs_file_close(&fs, &f); return e; }
    }
    lfs_file_seek(&fs, &f, 0, LFS_SEEK_END);
    e = lfs_file_write(&fs, &f, l, n * sizeof *l);
    int e2 = lfs_file_close(&fs, &f);
    return e < 0 ? e : e2;
}
static void a_hist(bool force) {                     // force : sans attendre la demi-heure
    static uint32_t derniere; uint8_t h[7]; hist_t l[31]; int n = 0;
    if (!fs_ok || !hal_date(h)) return;
    uint32_t q = (a_jour(h) * 24 + h[3]) * 2 + (h[4] >= 30);
    if (!derniere) derniere = q;
    if (q == derniere && !force) return;
    uint32_t quand = force ? q / 2 : derniere / 2;
    for (int i = 1; i < 32; i++) {
        qual_t c; memcpy(&c, (const void *)&qual[i], sizeof c);
        if (c.essais < a_vu[i].essais || c.echo < a_vu[i].echo) memset(&a_vu[i], 0, sizeof a_vu[i]);      // compteurs remis a zero depuis la page
        if (c.essais == a_vu[i].essais) continue;
        uint32_t dn = c.d_nb - a_vu[i].d_nb;
        l[n++] = (hist_t){ quand, i, postes[i].ord, dn ? (c.d_som - a_vu[i].d_som) / dn : 0, c.essais - a_vu[i].essais, a_ecart(c.echo, a_vu[i].echo), a_ecart(c.acquit, a_vu[i].acquit),
                           a_ecart(c.lecture, a_vu[i].lecture), a_ecart(c.fin, a_vu[i].fin) };
        a_vu[i] = c;
    }
    derniere = q;
    if (n) a_hist_ecrit(l, n);
}
// ---- sauvegardes : ".sauve/AAAAMMJJHHMM/DISQUE/FICHIER", preparees dans ".sauve/tmp" ----
enum { SV_REPOS, SV_EN_COURS, SV_ERREUR };
static struct { uint8_t etat, erreur; uint16_t fichiers; char d[17], f[13]; uint32_t debut; } sv;
static void sv_nom(char *o, const uint8_t *h) { sprintf(o, "20%02u%02u%02u%02u%02u", h[2] % 100, h[1] % 100, h[0] % 100, h[3] % 100, h[4] % 100); }
static bool sv_est(const char *n) { if (strlen(n) != 12) return false; for (; *n; n++) if (*n < '0' || *n > '9') return false; return true; }
// Nom suivant dans un repertoire (littlefs les range par ordre croissant)
static bool sv_suiv(lfs_t *v, const char *rep, int type, char *nom, size_t max) {
    lfs_dir_t d; struct lfs_info i; bool ok = false;
    if (lfs_dir_open(v, &d, rep) < 0) return false;
    while (!ok && lfs_dir_read(v, &d, &i) > 0) if (i.type == type && i.name[0] != '.' && strlen(i.name) < max && strcmp(i.name, nom) > 0) { strcpy(nom, i.name); ok = true; }
    lfs_dir_close(v, &d);
    return ok;
}
static void sv_efface(const char *rep) {             // un jeu complet, ou un reste
    char d[64], ch[80], n[17] = "", f[17];
    snprintf(d, sizeof d, ".sauve/%s", rep);
    while (n[0] = 0, sv_suiv(&fs2, d, LFS_TYPE_DIR, n, sizeof n)) {
        snprintf(ch, sizeof ch, "%s/%s", d, n); size_t l = strlen(ch);
        while (f[0] = 0, sv_suiv(&fs2, ch, LFS_TYPE_REG, f, sizeof f)) { snprintf(ch + l, sizeof ch - l, "/%s", f); if (lfs_remove(&fs2, ch) < 0) return; ch[l] = 0; }
        if (lfs_remove(&fs2, ch) < 0) return;
    }
    lfs_remove(&fs2, d);
}
static int sv_lance(void) {
    uint8_t h[7];
    if (f_ext != X_PRET) return E_DISQUE;
    if (!hal_date(h)) return E_PARAM;
    uint32_t pris = fs.block_count * 4 - f_libre_ko(&fs);
    char n[17] = "", vieux[17]; int nb = 0;          // trop a l'etroit : les plus anciennes laissent la place, jamais la derniere
    while (sv_suiv(&fs2, ".sauve", LFS_TYPE_DIR, n, sizeof n)) nb += sv_est(n);
    while (f_libre_ko(&fs2) < pris + pris / 8 + 16) {
        vieux[0] = 0; bool un = false;
        while (sv_suiv(&fs2, ".sauve", LFS_TYPE_DIR, vieux, sizeof vieux)) if (sv_est(vieux)) { un = true; break; }
        if (!un || nb < 2) { sv.etat = SV_ERREUR; sv.erreur = E_PLEIN; return E_PLEIN; }
        sv_efface(vieux); nb--;
    }
    lfs_mkdir(&fs2, ".sauve"); sv_efface("tmp");
    int e = lfs_mkdir(&fs2, ".sauve/tmp");
    if (e < 0) { sv.etat = SV_ERREUR; sv.erreur = f_err(e); return sv.erreur; }
    memset(&sv, 0, sizeof sv); sv.etat = SV_EN_COURS;
    return sv_suiv(&fs, "/", LFS_TYPE_DIR, sv.d, sizeof sv.d) ? 0 : E_ABSENT;
}
static int j_copie(lfs_t *S, const char *a, lfs_t *D, const char *b);
static void sv_pas(void) {                           // un fichier a la fois
    char a[40], b[64]; int e = 0;
    if (f_ext != X_PRET) { sv.etat = SV_ERREUR; sv.erreur = E_DISQUE; return; }
    snprintf(b, sizeof b, ".sauve/tmp/%s", sv.d);
    if (!sv.f[0] && (e = lfs_mkdir(&fs2, b)) == LFS_ERR_EXIST) e = 0;
    if (e >= 0 && sv_suiv(&fs, sv.d, LFS_TYPE_REG, sv.f, sizeof sv.f)) {
        snprintf(a, sizeof a, "%s/%s", sv.d, sv.f); snprintf(b, sizeof b, ".sauve/tmp/%s/%s", sv.d, sv.f);
        e = j_copie(&fs, a, &fs2, b);
        sv.fichiers++;
    } else if (e >= 0) {
        sv.f[0] = 0;
        if (!sv_suiv(&fs, "/", LFS_TYPE_DIR, sv.d, sizeof sv.d)) {          // termine : le jeu prend son nom definitif
            uint8_t h[7]; char n[17]; hal_date(h); sv_nom(n, h); snprintf(b, sizeof b, ".sauve/%s", n);
            if ((e = lfs_rename(&fs2, ".sauve/tmp", b)) >= 0) {
                sv.etat = SV_REPOS;
                int nb = 0; n[0] = 0; while (sv_suiv(&fs2, ".sauve", LFS_TYPE_DIR, n, sizeof n)) nb += sv_est(n);
                while (nb-- > R.copies) { n[0] = 0; while (sv_suiv(&fs2, ".sauve", LFS_TYPE_DIR, n, sizeof n) && !sv_est(n)) ; sv_efface(n); }
            }
        }
    }
    if (e < 0) { sv.etat = SV_ERREUR; sv.erreur = f_err(e); sv_efface("tmp"); }
}
static bool sv_due(void) {                           // la derniere date d'assez longtemps
    uint8_t h[7], v[7] = { 0 }; char n[17] = "", der[17] = "";
    if (!R.sauve || f_ext != X_PRET || !hal_date(h)) return false;
    while (sv_suiv(&fs2, ".sauve", LFS_TYPE_DIR, n, sizeof n)) if (sv_est(n)) strcpy(der, n);
    if (!der[0]) return true;
    v[2] = (der[2] - '0') * 10 + der[3] - '0'; v[1] = (der[4] - '0') * 10 + der[5] - '0'; v[0] = (der[6] - '0') * 10 + der[7] - '0';
    return a_jour(h) >= a_jour(v) + R.sauve;
}
// Appele par le coeur 1 ; calme : ms depuis le dernier echange. Vrai s'il a travaille.
static bool a_fond(uint32_t ms, uint32_t calme) {
    static uint32_t hist, due, echec;
    if (sv.etat == SV_EN_COURS) {
        if (!sv.debut) sv.debut = ms;
        if (calme < (ms - sv.debut > 600000 ? 150u : 1500u)) return false;       // dix minutes sans calme : on se glisse entre deux echanges
        sv_pas();
        return true;
    }
    if (calme < 3000) return false;
    if (ms - hist > 20000) { hist = ms; a_hist(false); return true; }
    if (ms - due > 60000) {
        due = ms;
        if (sv.etat == SV_ERREUR && ms - echec < 3600000) return false;          // nouvel essai au bout d'une heure
        if (sv_due()) { echec = ms; sv_lance(); return true; }
    }
    return false;
}
static int sv_liste(char *o, uint32_t max) {
    char n[17] = "", d[17], ch[40]; bool v = false;
    int l = sprintf(o, "{\"etat\":%d,\"erreur\":%d,\"fichiers\":%u,\"disque\":\"%s\",\"jeux\":[", sv.etat, sv.etat == SV_ERREUR ? sv.erreur : 0, sv.fichiers, sv.d);
    if (f_ext == X_PRET) while (l < (int)max - 1200 && sv_suiv(&fs2, ".sauve", LFS_TYPE_DIR, n, sizeof n)) {
        if (!sv_est(n)) continue;
        l += sprintf(o + l, "%s[\"%s\"", v ? "," : "", n); v = true; d[0] = 0;
        snprintf(ch, sizeof ch, ".sauve/%s", n);
        for (int k = 0; k < 50 && sv_suiv(&fs2, ch, LFS_TYPE_DIR, d, sizeof d); k++) l += sprintf(o + l, ",\"%s\"", d);
        l += sprintf(o + l, "]");
    }
    return l + sprintf(o + l, "]}");
}
// Remet une disquette comme a la date choisie, un fichier par appel. b : disque ; apres : dernier fichier rendu.
static int sv_rend(const char *jeu, const char *d, char *apres) {
    char a[64], b[40]; struct lfs_info i; int e;
    if (f_ext != X_PRET || !sv_est(jeu)) return E_DISQUE;
    if (f_vol(d) != &fs) return E_EXISTE;            // une disquette de ce nom vit sur l'extension
    snprintf(a, sizeof a, ".sauve/%s/%s", jeu, d);
    if (lfs_stat(&fs2, a, &i) < 0) return E_ABSENT;
    if (!*apres) lfs_mkdir(&fs, d);
    if (!sv_suiv(&fs2, a, LFS_TYPE_REG, apres, 13)) { *apres = 0; return 0; }
    snprintf(a, sizeof a, ".sauve/%s/%s/%s", jeu, d, apres); snprintf(b, sizeof b, "%s/%s", d, apres);
    if ((e = f_occupe(b))) return e;
    return f_err(j_copie(&fs2, a, &fs, b));
}
