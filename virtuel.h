// Poste emule par la page web : il n'est pas sur la ligne. Sa consigne arrive par HTTP avec les donnees qu'elle designe ;
// ce que le serveur ferait dans sa memoire part dans la reponse : 'W' page adresse(2) longueur(2) donnees, 'C' longueur consigne.
#pragma once
static bool v_poste[32];                            // numeros tenus par un poste emule
static bool v_on, v_trop;                           // echange en cours ; reponse trop longue
static uint8_t *v_out; static uint32_t v_len, v_max;
static const uint8_t *v_zone; static uint32_t v_nz; static uint16_t v_adr; static uint8_t v_page, v_der[2];
// Les trames qu'un vrai poste aurait echangees pour la meme demande, pour la page Technique (b : dest, controle, source, donnees)
static void (*v_note)(bool tx, const uint8_t *b, uint32_t garde, uint32_t total);
static void v_trame(lien_t *l, bool tx, uint8_t ctrl, const uint8_t *d, uint32_t n) {
    uint8_t b[64] = { tx ? l->p : 0, ctrl, tx ? 0 : l->p };
    uint32_t k = F_MIN(n, 61u);
    if (!v_note || s_muet) return;
    if (k) memcpy(b + 3, d, k);
    v_note(tx, b, k + 3, n + 3);
}
static void v_envoi(lien_t *l, uint8_t ordre, const uint8_t *d, uint32_t n) {       // ordre, trame longue, acquit
    v_trame(l, true, ordre | (ordre == 0xD0 ? n / 4 : l->n), NULL, 0);
    v_trame(l, true, l->n, d, n);
    l->n = (l->n + 1) & 7;
    v_trame(l, false, 0xE0 | l->n, NULL, 0);
}
static void v_annonce(lien_t *l, uint8_t page, uint16_t adr, uint32_t n) {
    uint8_t c[12] = { 0, 0, n >> 8, n, page, adr >> 8, adr, l->ord, l->appl };
    v_envoi(l, 0xD0, c, 12);
}
static uint8_t *v_place(uint32_t n) {
    if (v_trop || v_len + n > v_max) { v_trop = true; return NULL; }
    v_len += n;
    return v_out + v_len - n;
}
static bool v_consigne(const uint8_t *c, uint32_t n) {
    uint8_t *o = c[0] ? v_place(n + 2) : v_out;     // code tache 0 : simple annonce d'un transfert
    if (!o) return false;
    if (c[0]) { o[0] = 'C'; o[1] = n; memcpy(o + 2, c, n); }
    return true;
}
static bool v_ecrit(uint8_t page, uint16_t adr, const uint8_t *d, uint32_t n) {
    uint8_t *o = v_place(n + 6);
    if (!o) return false;
    o[0] = 'W'; o[1] = page; o[2] = adr >> 8; o[3] = adr; o[4] = n >> 8; o[5] = n; memcpy(o + 6, d, n);
    if (n == 2) memcpy(v_der, d, 2);
    return true;
}
static bool v_lit(uint8_t page, uint16_t adr, uint8_t *d, uint32_t n) {
    if (adr == 0xEFFA && n == 2) { memcpy(d, v_der, 2); return true; }      // epreuve de la cartouche de 64 Ko : l'emulateur en a une
    if (page != v_page || adr < v_adr || adr - v_adr + n > v_nz) return false;
    memcpy(d, v_zone + (adr - v_adr), n);
    return true;
}
