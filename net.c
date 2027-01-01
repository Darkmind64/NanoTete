// WiFi, page web, journal a distance et mise a jour du firmware par le reseau
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <strings.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "lwip/tcp.h"
#include "lwip/netif.h"
#include "lwip/apps/mdns.h"
#include "lwip/apps/sntp.h"
#include "net.h"
#include "hardware/structs/qmi.h"
#include "gardien/gardien.h"
#include <ctype.h>
#include <stdlib.h>
#include "page.h"

#define OTA_MAX   (G_TAILLE + G_PLACE)     // gardien + firmware
#define CFG_OFF   0x3F0000u
#define CFG_MAGIC 0x4E523032u

typedef struct { uint32_t magic; char ssid[33], pass[65], key[33]; uint32_t crc; } cfg_t;
static cfg_t cfg;
static bool have_cfg, wifi_up, http_on;
static absolute_time_t next_try;
static int tries;

#define crc32(d, n) g_crc(d, n, 0)
static const uint8_t *flash_at(uint32_t off) { return (const uint8_t *)(XIP_BRUT + off); }

static void flash_put(uint32_t off, const uint8_t *page, size_t n) {     // n multiple de 4096
    uint32_t s = save_and_disable_interrupts();
    flash_range_erase(off, n);
    flash_range_program(off, page, n);
    restore_interrupts(s);
}

// ---- mise a jour ----
static uint8_t sect[FLASH_SECTOR_SIZE] __attribute__((aligned(4)));
static const uint8_t *g_lit(uint32_t off) { return flash_at(off); }
static void g_efface(uint32_t off) { flash_efface(off); }
static void g_prog(uint32_t off, const uint8_t *p) { flash_page(off, p); }
static uint32_t ota_len, ota_got, ota_crc;
static bool ota_busy;
static absolute_time_t ota_go;

// L'emplacement d'ou nous tournons se lit dans la traduction d'adresses posee par le gardien
static int ota_ici(void) { return (qmi_hw->atrans[0] & 0xFFF) * 4096 == G_OFF[1]; }
static uint32_t ota_somme; static bool ota_signe;
static void ota_byte_block(const uint8_t *d, size_t n) {
    while (n) {
        uint32_t p = ota_got % FLASH_SECTOR_SIZE, k = MIN(n, FLASH_SECTOR_SIZE - p);
        if (!p) memset(sect, 0xFF, sizeof sect);
        memcpy(sect + p, d, k);
        d += k; n -= k; ota_got += k;
        if (ota_got % FLASH_SECTOR_SIZE == 0 || ota_got == ota_len) {
            uint32_t o = (ota_got - 1) / FLASH_SECTOR_SIZE * FLASH_SECTOR_SIZE;             // le fichier commence par le gardien, deja en place
            ota_somme = g_crc(sect, ota_got - o, ota_somme);
            if (o == G_TAILLE - FLASH_SECTOR_SIZE) ota_signe = !memcmp(sect + FLASH_SECTOR_SIZE - 16, G_SIGNE, 16);
            if (o >= G_TAILLE && ota_signe) flash_put(G_OFF[!ota_ici()] + o - G_TAILLE, sect, FLASH_SECTOR_SIZE);
            watchdog_update();
        }
    }
}

// ---- serveur HTTP minimal ----
enum { C_ENTETE, C_CORPS, C_OTA, C_ENVOI, C_FINI };
typedef struct {
    struct tcp_pcb *pcb; char hdr[1025]; uint16_t n; uint8_t st, idle; bool fixe, garde;     // garde : occupe le tampon commun
    const char *d; char *copie; uint32_t reste, lu, corps;
    char tete[320]; uint16_t ntete;
} conn_t;
static char body[8300];
static conn_t *tampon_a;

static const char *hfind(conn_t *c, const char *name) {
    size_t l = strlen(name);
    for (char *p = strstr(c->hdr, "\r\n"); p; p = strstr(p, "\r\n")) {
        p += 2;
        if (!strncasecmp(p, name, l)) { p += l; while (*p == ' ') p++; return p; }
    }
    return NULL;
}
static bool authorized(conn_t *c) {
    const char *k = hfind(c, "X-Cle:");
    size_t l = strlen(cfg.key);
    return k && l >= 8 && !strncmp(k, cfg.key, l) && k[l] == '\r';
}
// parametre de l'URL, decode
static bool arg(conn_t *c, const char *nom, char *o, size_t max) {
    char *f = strstr(c->hdr, " HTTP/"), *p = strchr(c->hdr, '?');
    size_t l = strlen(nom), k = 0;
    *o = 0;
    for (; p && f && p < f; p = strchr(p + 1, '&')) {
        if (strncmp(p + 1, nom, l) || p[1 + l] != '=') continue;
        for (p += l + 2; p < f && *p != '&' && k < max - 1; p++) {
            char x[3] = { p[1], p[1] ? p[2] : 0, 0 };
            if (*p == '%' && isxdigit((uint8_t)x[0]) && isxdigit((uint8_t)x[1])) { o[k++] = strtoul(x, NULL, 16); p += 2; } else o[k++] = *p == '+' ? ' ' : *p;
        }
        o[k] = 0;
        return true;
    }
    return false;
}
static uint32_t arg_n(conn_t *c, const char *nom) { char t[16]; return arg(c, nom, t, sizeof t) ? strtoul(t, NULL, 10) : 0; }

static void pousse(conn_t *c) {
    if (c->ntete) {                                          // plus de memoire tout a l'heure : l'en-tete attend son tour
        if (tcp_write(c->pcb, c->tete, c->ntete, TCP_WRITE_FLAG_COPY | TCP_WRITE_FLAG_MORE) != ERR_OK) { tcp_output(c->pcb); return; }
        c->ntete = 0;
    }
    while (c->reste) {
        uint32_t k = MIN(c->reste, (uint32_t)MIN(tcp_sndbuf(c->pcb), 2 * TCP_MSS));
        if (k < MIN(c->reste, 512u) || tcp_write(c->pcb, c->d, k, c->fixe ? 0 : TCP_WRITE_FLAG_COPY) != ERR_OK) break;
        c->d += k; c->reste -= k;
    }
    tcp_output(c->pcb);
    if (!c->reste) { c->st = C_FINI; if (tampon_a == c) tampon_a = NULL; }
}
static void reply(conn_t *c, const char *st, const char *type, const char *extra, const char *d, size_t n, bool fixed) {
    c->ntete = snprintf(c->tete, sizeof c->tete, "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %u\r\nCache-Control: no-store\r\n%sConnection: close\r\n\r\n",
                     st, type, (unsigned)n, extra);
    c->d = d; c->reste = n; c->fixe = fixed; c->st = C_ENVOI;
    pousse(c);
    if (c->reste && !fixed && d != (char *)tampon) {         // ce texte resservira a une autre connexion : on garde la suite a part
        if ((c->copie = malloc(c->reste))) { memcpy(c->copie, c->d, c->reste); c->d = c->copie; } else { c->reste = 0; c->st = C_FINI; }
    }
}
static void text(conn_t *c, const char *st, const char *m) { reply(c, st, "text/plain; charset=utf-8", "", m, strlen(m), false); }
static void resultat(conn_t *c, int e) {                    // le code d'erreur du nanoreseau est traduit par la page
    char t[24]; snprintf(t, sizeof t, "%d", e);
    text(c, e ? "409 Refus" : "200 OK", t);
}
static bool prend_tampon(conn_t *c) {
    if ((tampon_a && tampon_a != c) || !travail_libre()) { text(c, "503 Occupe", "occupe"); return false; }
    tampon_a = c;
    return true;
}

static void ota_finish(conn_t *c) {
    ota_busy = false;
    int k = !ota_ici();
    bool ok = ota_somme == ota_crc && ota_signe && g_lancable(k);
    if (!ok) { text(c, "422 Invalide", "Image refusee, ancien firmware conserve\n"); out("!!! mise a jour refusee (controle)\n"); ota_go = make_timeout_time_ms(1000); ota_len = 0; return; }
    g_propose(k, ota_len - G_TAILLE, g_crc(flash_at(G_OFF[k]), ota_len - G_TAILLE, 0));
    text(c, "200 OK", "Image verifiee, essai du nouveau firmware\n");
    ota_go = make_timeout_time_ms(800);
}
#define EST(m) (!strncmp(c->hdr, m, sizeof m - 1) && strchr("? ", c->hdr[sizeof m - 1]))
// Requetes POST : tout le corps est deja dans le tampon
static void ordre(conn_t *c) {
    char d[40], f[40], n[40]; uint32_t l = c->lu, z = 0; int p = arg_n(c, "p");
    arg(c, "d", d, sizeof d); arg(c, "f", f, sizeof f); arg(c, "n", n, sizeof n);
    bool poste = p > 0 && p < 32;
    if (EST("POST /fichier")) { travail_pos = arg_n(c, "o"); resultat(c, travail(J_ECRIRE, 0, d, f, &l)); }
    else if (EST("POST /suppr")) resultat(c, travail(J_SUPPR, 0, d, f, &z));
    else if (EST("POST /renomme")) { strcpy((char *)tampon, n); resultat(c, travail(J_RENOMME, 0, d, f, &z)); }
    else if (EST("POST /disque")) resultat(c, travail(J_DISQUE, arg_n(c, "x") != 0, d, "", &z));
    else if (EST("POST /ote")) resultat(c, travail(J_OTE_DISQUE, 0, d, "", &z));
    else if (EST("POST /monte")) resultat(c, travail(J_MONTE, arg_n(c, "l") - 1, d, "", &z));
    else if (EST("POST /suppr_imp")) resultat(c, travail(J_IMP_SUPPR, 0, f, "", &z));
    else if (EST("POST /tableau")) { tampon[MIN(l, 30u)] = 0; resultat(c, travail(J_TABLEAU, 0, "", "", &z)); }
    else if (EST("POST /message") && poste) { tampon[MIN(l, 400u)] = 0; resultat(c, travail(J_MESSAGE, p, "", "", &z)); }
    else if (EST("POST /programme") && poste) resultat(c, travail(J_PROGRAMME, p, d, f, &z));
    else if (EST("POST /module") && poste) resultat(c, travail(J_MODULE, p, d, f, &z));
    else if (EST("POST /ecran") && poste) {
        int e = travail(J_ECRAN, p, "", "", &z);
        if (e) resultat(c, e); else reply(c, "200 OK", "application/octet-stream", "", (char *)tampon, z, false);
    } else if (EST("POST /tele") && poste) {
        arg(c, "m", d, sizeof d); arg(c, "c", f, sizeof f);
        int e = travail(J_TELE, p, d, f, &l);
        if (e) resultat(c, e); else reply(c, "200 OK", "application/octet-stream", "", (char *)tampon, l, false);
    } else if (EST("POST /stop") && poste) resultat(c, travail(J_STOP, p, "", "", &z));
    else if (EST("POST /mode")) resultat(c, travail(J_MODE, arg_n(c, "t") != 0, "", "", &z));
    else if (EST("POST /protege")) resultat(c, travail(J_PROTEGE, arg_n(c, "l") != 0, d, f, &z));
    else if (EST("POST /imprime")) { tampon[0] = MAX(1u, MIN(arg_n(c, "x"), 10u)); tampon[1] = arg_n(c, "i") & 3; resultat(c, travail(J_IMPRIME, arg_n(c, "m"), d, f, &z)); }
    else if (EST("POST /sauve")) resultat(c, travail(J_SV_LANCE, 0, "", "", &z));
    else if (EST("POST /jette")) resultat(c, travail(J_SV_JETE, 0, d, "", &z));
    else if (EST("POST /rend")) {                           // d : jeu, f : disquette, corps : dernier fichier rendu
        int e = travail(J_SV_REND, 0, d, f, &l);
        if (e) resultat(c, e); else { tampon[l] = 0; text(c, "200 OK", (char *)tampon); }
    }
    else if (EST("POST /ext_monte")) resultat(c, travail(J_EXT_MONTE, 0, "", "", &z));
    else if (EST("POST /ext_formate")) resultat(c, travail(J_EXT_FORMATE, 0, "", "", &z));
    else if (EST("POST /deplace")) {
        int e = travail(J_DEPLACE, arg_n(c, "debut") != 0, d, "", &z);
        if (e) resultat(c, e); else { char t[8]; snprintf(t, sizeof t, "%u", tampon[0] << 8 | tampon[1]); text(c, "200 OK", t); }
    }
    else if (EST("POST /formate")) resultat(c, travail(J_FORMATE, 0, "", "", &z));
    else if (EST("POST /poste") && poste) {                         // poste emule par la page
        if (!tete_active()) { text(c, "409 Refus", "-1"); return; }
        int e = travail(J_POSTE, p, arg_n(c, "fin") ? "fin" : "", "", &l);
        if (e) resultat(c, e); else reply(c, "200 OK", "application/octet-stream", "", (char *)tampon, l, false);
    }
    else if (EST("POST /script") && poste) {
        int e = travail(J_SCRIPT, p, "", "", &l);
        if (e) resultat(c, e); else reply(c, "200 OK", "application/octet-stream", "", (char *)tampon, l, false);
    } else text(c, "404 Inconnu", "?\n");
}
static void request(conn_t *c) {
    if (ota_busy) { text(c, "503 Occupe", "mise a jour en cours"); return; }
    char d[40], f[40];
    if (!strncmp(c->hdr, "GET / ", 6) || !strncmp(c->hdr, "GET /?", 6)) reply(c, "200 OK", "text/html; charset=utf-8", "Content-Encoding: gzip\r\n", (const char *)PAGE, sizeof PAGE, true);
    else if (!strncmp(c->hdr, "GET /emul.js", 12)) reply(c, "200 OK", "text/javascript; charset=utf-8", "Content-Encoding: gzip\r\n", (const char *)EMUL, sizeof EMUL, true);
    else if (EST("GET /log")) {
        uint32_t n = arg_n(c, "n");
        size_t l = log_read(&n, body, 8192);
        char x[40]; snprintf(x, sizeof x, "X-Suite: %lu\r\n", (unsigned long)n);
        reply(c, "200 OK", "text/plain; charset=utf-8", x, body, l, false);
    } else if (EST("GET /suivi")) reply(c, "200 OK", "application/json", "", body, suivi_json(arg_n(c, "n"), body, sizeof body), false);
    else if (EST("GET /trames")) { uint32_t n = arg_n(c, "n"); size_t l = trames_read(&n, (uint8_t *)body, 8192); reply(c, "200 OK", "application/octet-stream", "", body, l, false); }
    else if (EST("GET /reglages")) reply(c, "200 OK", "application/json", "", body, reglages_json(body, sizeof body), false);
    else if (EST("GET /liaison")) reply(c, "200 OK", "application/json", "", body, liaison_json(body, sizeof body), false);
    else if (EST("GET /historique") || EST("GET /sauvegardes")) {
        if (!prend_tampon(c)) return;
        uint32_t l = 0; bool h = EST("GET /historique"); int e = travail(h ? J_HISTO : J_SV_LISTE, 0, "", "", &l);
        if (e) resultat(c, e); else reply(c, "200 OK", h ? "application/octet-stream" : "application/json", "", (char *)tampon, l, false);
    } else if (EST("GET /tableau")) reply(c, "200 OK", "application/json", "", body, tableau_json(body, sizeof body), false);
    else if (EST("GET /brut")) reply(c, "200 OK", "application/octet-stream", "", body, cap_read(arg_n(c, "n"), body, 8192), false);
    else if (EST("GET /etat")) {
        state_json(body, sizeof body);
        reply(c, "200 OK", "application/json", "", body, strlen(body), false);
    } else if (EST("GET /disques") || EST("GET /impressions") || EST("GET /fichier") || EST("GET /impression")) {
        if (!prend_tampon(c)) return;
        uint32_t l = 0; int op = EST("GET /disques") ? J_LISTE : EST("GET /impressions") ? J_IMP_LISTE : EST("GET /fichier") ? J_LIRE : J_IMP_LIRE;
        arg(c, "d", d, sizeof d); arg(c, "f", f, sizeof f);
        if (op == J_LIRE || op == J_IMP_LIRE) travail_pos = arg_n(c, "o");
        int e = travail(op, 0, op == J_IMP_LIRE ? f : d, f, &l);
        if (e) resultat(c, e);
        else reply(c, "200 OK", op == J_LISTE || op == J_IMP_LISTE ? "application/json" : "application/octet-stream", "", (char *)tampon, l, false);
    } else if (!strncmp(c->hdr, "POST ", 5) && !(EST("POST /ota") ? authorized(c) : hfind(c, "X-NanoTete:") != NULL))
        text(c, "403 Refuse", "Cle (mise a jour) ou en-tete X-NanoTete absent\n");      // en-tete maison : un autre site web ne peut pas l'envoyer
    else if (EST("POST /cmd")) { arg(c, "c", d, sizeof d); do_cmd(d[0]); text(c, "200 OK", "ok\n"); }
    else if (EST("POST /reglages")) {                       // ?nom=valeur&... ; defaut=1 : repartir des valeurs d'usine ; essai=1 : sans les garder
        char *q = strchr(c->hdr, '?'), *fin = strstr(c->hdr, " HTTP/"), v[24]; bool ok = true;
        if (!travail_libre()) { text(c, "503 Occupe", ""); return; }
        reglages_debut(arg_n(c, "defaut"));
        for (; ok && q && fin && q < fin; q = strchr(q + 1, '&')) {
            char nom[16]; size_t k = 0; const char *z = q + 1;
            while (z < fin && *z != '=' && *z != '&' && k < sizeof nom - 1) nom[k++] = *z++;
            nom[k] = 0;
            if (!strcmp(nom, "defaut") || !strcmp(nom, "essai")) continue;
            arg(c, nom, v, sizeof v); ok = reglages_pose(nom, v);
        }
        resultat(c, ok ? reglages_fin(!arg_n(c, "essai")) : 162);
    } else if (EST("POST /heure")) { uint32_t t = arg_n(c, "t"); if (t > 1700000000 && !heure_connue()) heure_regle(t); text(c, "200 OK", "ok\n"); }
    else if (EST("POST /ota")) {
        const char *l = hfind(c, "Content-Length:"), *k = hfind(c, "X-Crc32:");
        uint32_t n = l ? strtoul(l, NULL, 10) : 0;
        if (ota_busy || !k || n < 4096 || n > OTA_MAX) { text(c, "400 Invalide", "Requete OTA invalide\n"); return; }
        ota_len = n; ota_got = 0; ota_somme = 0; ota_signe = false; ota_crc = strtoul(k, NULL, 16);
        ota_busy = true; c->st = C_OTA;
        out(">>> mise a jour recue (%lu octets)\n", (unsigned long)n);
        safe_stop();
    } else if (!strncmp(c->hdr, "POST ", 5)) {
        const char *l = hfind(c, "Content-Length:");
        c->corps = l ? strtoul(l, NULL, 10) : 0; c->lu = 0;
        if (c->corps >= TAMPON) { text(c, "413 Trop gros", "160"); return; }
        if (!prend_tampon(c)) return;
        c->st = C_CORPS;
        if (!c->corps) ordre(c);
    } else text(c, "404 Inconnu", "?\n");
}
static void feed(conn_t *c, const char *d, size_t n) {
    while (n && c->st == C_ENTETE) {
        if (c->n >= sizeof c->hdr - 1) { text(c, "431 Trop long", ""); return; }
        c->hdr[c->n++] = *d++; n--;
        c->hdr[c->n] = 0;
        if (c->n >= 4 && !memcmp(c->hdr + c->n - 4, "\r\n\r\n", 4)) request(c);
    }
    if (c->st == C_OTA && n) {
        ota_byte_block((const uint8_t *)d, MIN(n, ota_len - ota_got));
        if (ota_got == ota_len) ota_finish(c);
    } else if (c->st == C_CORPS && n) {
        n = MIN(n, c->corps - c->lu);
        memcpy(tampon + c->lu, d, n); c->lu += n;
        if (c->lu == c->corps) ordre(c);
    }
}
static void conn_free(conn_t *c) {
    if (c->st == C_OTA) { ota_busy = false; ota_len = 0; ota_go = make_timeout_time_ms(500); }      // transfert coupe : redemarrage
    if (tampon_a == c) tampon_a = NULL;
    free(c->copie); free(c);
}
static err_t finish(conn_t *c) {
    struct tcp_pcb *pcb = c->pcb;
    tcp_arg(pcb, NULL); tcp_recv(pcb, NULL); tcp_sent(pcb, NULL); tcp_err(pcb, NULL); tcp_poll(pcb, NULL, 0);
    conn_free(c);
    if (tcp_close(pcb) != ERR_OK) { tcp_abort(pcb); return ERR_ABRT; }
    return ERR_OK;
}
static err_t on_recv(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err) {
    conn_t *c = arg;
    (void)err;
    if (!p) return finish(c);
    for (struct pbuf *b = p; b; b = b->next) feed(c, b->payload, b->len);
    c->idle = 0;
    tcp_recved(pcb, p->tot_len);
    pbuf_free(p);
    return c->st == C_FINI ? finish(c) : ERR_OK;
}
static err_t on_sent(void *arg, struct tcp_pcb *pcb, uint16_t n) {
    conn_t *c = arg; (void)pcb; (void)n;
    c->idle = 0;
    if (c->st == C_ENVOI) pousse(c);
    return c->st == C_FINI ? finish(c) : ERR_OK;
}
static void on_err(void *arg, err_t e) { (void)e; if (arg) conn_free(arg); }
static err_t on_poll(void *arg, struct tcp_pcb *pcb) {
    conn_t *c = arg; (void)pcb;
    if (c->st == C_ENVOI) pousse(c);
    return c->st == C_FINI || ++c->idle > 5 ? finish(c) : ERR_OK;
}
static err_t on_accept(void *arg, struct tcp_pcb *pcb, err_t err) {
    (void)arg;
    if (err != ERR_OK || !pcb) return ERR_VAL;
    conn_t *c = calloc(1, sizeof *c);
    if (!c) { tcp_abort(pcb); return ERR_ABRT; }
    c->pcb = pcb;
    tcp_arg(pcb, c); tcp_recv(pcb, on_recv); tcp_sent(pcb, on_sent); tcp_err(pcb, on_err); tcp_poll(pcb, on_poll, 4);
    return ERR_OK;
}

// ---- configuration par USB : \x01 ssid TAB motdepasse TAB cle LF ----
bool net_config_char(int ch) {
    static char l[140]; static int n = -1;
    if (ch == 1) { n = 0; return true; }
    if (n < 0) return false;
    if (ch != '\n') { if (n < (int)sizeof l - 1) l[n++] = ch; return true; }
    l[n] = 0; n = -1;
    char *p = strchr(l, '\t'), *k = p ? strchr(p + 1, '\t') : NULL;
    if (k) { *p++ = 0; *k++ = 0; }
    if (!k || !*l || strlen(l) > 32 || strlen(p) > 64 || strlen(k) > 32 || strlen(k) < 8) { memset(l, 0, sizeof l); out("CONFIG REFUSEE\n"); return true; }
    memset(&cfg, 0, sizeof cfg);
    cfg.magic = CFG_MAGIC;
    strcpy(cfg.ssid, l); strcpy(cfg.pass, p); strcpy(cfg.key, k);
    memset(l, 0, sizeof l);
    cfg.crc = crc32((uint8_t *)&cfg, offsetof(cfg_t, crc));
    out("CONFIG OK, redemarrage\n");
    safe_stop();
    memset(sect, 0xFF, sizeof sect);
    memcpy(sect, &cfg, sizeof cfg);
    flash_put(CFG_OFF, sect, sizeof sect);
    sleep_ms(100);
    watchdog_reboot(0, 0, 10);
    while (true) tight_loop_contents();
}

static int scan_cb(void *env, const cyw43_ev_scan_result_t *r) {
    (void)env;
    if (r) out("  %.*s  canal %u  %d dBm\n", r->ssid_len, r->ssid, r->channel, r->rssi);
    return 0;
}
void net_scan(void) {
    cyw43_wifi_scan_options_t o = { 0 };
    out("Reseaux 2,4 GHz visibles :\n");
    if (cyw43_wifi_scan(&cyw43_state, &o, NULL, scan_cb)) out("  recherche impossible pour l'instant\n");
}
void net_status(void) {
    if (!have_cfg) out("WiFi : non configure (wifi.ps1)\n");
    else if (wifi_up) out("WiFi : connecte, http://%s/ ou http://%s.local/\n", ip4addr_ntoa(netif_ip4_addr(netif_default)), reg_hote());
    else out("WiFi : recherche de %s\n", cfg.ssid);
}

static void gardien_debut(void);
void net_init(void) {
    gardien_debut();
    memcpy(&cfg, flash_at(CFG_OFF), sizeof cfg);
    have_cfg = cfg.magic == CFG_MAGIC && crc32((uint8_t *)&cfg, offsetof(cfg_t, crc)) == cfg.crc;
    if (cyw43_arch_init_with_country(CYW43_COUNTRY_FRANCE)) { out("!!! puce WiFi en erreur\n"); have_cfg = false; return; }
    cyw43_arch_enable_sta_mode();
    netif_set_hostname(&cyw43_state.netif[CYW43_ITF_STA], reg_hote());
    cyw43_wifi_pm(&cyw43_state, CYW43_PERFORMANCE_PM);
    next_try = get_absolute_time();
}

// Essai d'une mise a jour : confirmee quand le WiFi, le serveur web et le coeur 1 ont tenu 25 s, abandonnee au bout de 4 min
static bool g_essai; static uint8_t g_echecs;
bool gardien_essai(void) { return g_essai; }
int gardien_echecs(void) { return g_echecs; }
int gardien_case(void) { return ota_ici(); }
void gardien_confirme(void) { g_confirme(ota_ici()); }          // sur le coeur 1
static void gardien_debut(void) { g_etat_t e; g_cherche(&e); g_essai = e.essai == ota_ici(); g_echecs = e.echecs; }
static void gardien_suite(void) {
    uint32_t s = time_us_64() / 1000000, z = 0;
    static uint32_t prochain = 25;
    if (!g_essai || ota_busy || s < prochain) return;
    prochain = s + 5;
    if (wifi_up && http_on && !tampon_a && travail_libre() && !travail(J_CONFIRME, 0, "", "", &z)) { gardien_debut(); if (!g_essai) out("Mise a jour confirmee\n"); }
    if (g_essai && s > 240) { out("Mise a jour non confirmee : redemarrage\n"); ota_len = 0; ota_go = make_timeout_time_ms(100); }
}

void net_poll(void) {
    static absolute_time_t tick;
    cyw43_arch_poll();
    if (!is_nil_time(ota_go) && time_reached(ota_go)) {
        watchdog_reboot(0, 0, 10);
        while (true) tight_loop_contents();
    }
    if (!time_reached(tick)) return;
    tick = make_timeout_time_ms(250);
    gardien_suite();

    int st = have_cfg ? cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA) : CYW43_LINK_DOWN;
    static bool led;
    led = st == CYW43_LINK_UP || !led;                  // fixe : connecte, clignotant : non
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, led && (reg_voyant() || st != CYW43_LINK_UP));
    if (!have_cfg) return;

    if (st == CYW43_LINK_UP) {
        if (wifi_up) return;
        wifi_up = true; tries = 0;
        if (!http_on) {
            http_on = true;
            sntp_setoperatingmode(SNTP_OPMODE_POLL);
            sntp_setservername(0, "fr.pool.ntp.org");
            if (reg_ntp()) sntp_init();
            mdns_resp_init();
            mdns_resp_add_netif(netif_default, reg_hote());
            struct tcp_pcb *l = tcp_new_ip_type(IPADDR_TYPE_ANY);
            if (l && tcp_bind(l, NULL, 80) == ERR_OK && (l = tcp_listen_with_backlog(l, 4))) tcp_accept(l, on_accept);
            else out("!!! serveur web non demarre\n");
        }
        net_status();
        return;
    }
    if (wifi_up) { wifi_up = false; out("WiFi : connexion perdue\n"); next_try = get_absolute_time(); }
    if (time_reached(next_try)) {
        next_try = make_timeout_time_ms(20000);
        if (tries) out("WiFi : echec (code %d), nouvel essai\n", st);
        uint32_t auth = !*cfg.pass ? CYW43_AUTH_OPEN : (tries & 1) ? CYW43_AUTH_WPA3_WPA2_AES_PSK : CYW43_AUTH_WPA2_AES_PSK;
        tries++;
        cyw43_arch_wifi_connect_async(cfg.ssid, *cfg.pass ? cfg.pass : NULL, auth);
    }
}
