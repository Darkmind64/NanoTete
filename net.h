#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#define VERSION "2.20"
#define TAMPON 65536
extern uint8_t tampon[TAMPON];       // echanges avec le coeur 1
enum { J_LISTE, J_LIRE, J_ECRIRE, J_SUPPR, J_RENOMME, J_DISQUE, J_OTE_DISQUE, J_MONTE, J_IMP_LISTE, J_IMP_LIRE, J_IMP_SUPPR,
       J_MESSAGE, J_PROGRAMME, J_MODULE, J_ECRAN, J_TABLEAU, J_SCRIPT, J_TELE, J_STOP, J_POSTE, J_MODE, J_PROTEGE, J_IMPRIME, J_FORMATE, J_CONFIRME, J_REGLE, J_EXT_FORMATE, J_EXT_MONTE, J_DEPLACE, J_HISTO, J_SV_LISTE, J_SV_LANCE, J_SV_REND, J_SV_JETE };
#define XIP_BRUT (XIP_BASE + 0x400000u)      // toute la flash, sans la traduction de l'emplacement courant
void flash_efface(uint32_t off);             // un secteur, une page ; coeur 1, ou coeur 0 une fois le coeur 1 arrete
void flash_page(uint32_t off, const uint8_t *p);
bool gardien_essai(void);
int gardien_echecs(void);
int gardien_case(void);
void gardien_confirme(void);
extern uint32_t travail_pos;         // position dans le fichier pour le prochain travail, remise a 0 ensuite
bool travail_libre(void);
int travail(int op, int n, const char *a, const char *b, uint32_t *len);   // 0, code nanoreseau, -1 poste muet, -2 delai
size_t tableau_json(char *b, size_t max);
bool tete_active(void);
void heure_regle(unsigned long utc);
bool heure_connue(void);
size_t reglages_json(char *b, size_t max);
bool reglages_pose(const char *nom, const char *v);  // dans une copie, prise en compte par reglages_fin
void reglages_debut(bool defauts);
int reglages_fin(bool garde);        // applique ; garde : ecrit aussi en flash
const char *reg_hote(void);
bool reg_voyant(void);
bool reg_ntp(void);
void out(const char *fmt, ...) __attribute__((format(printf, 1, 2)));   // USB + journal web
void do_cmd(int c);                 // commandes d'une lettre
void state_json(char *b, size_t n);
size_t suivi_json(uint32_t n, char *b, size_t max);
void safe_stop(void);               // coupe l'emission et le coeur 1 avant toute ecriture flash
uint32_t log_total(void);
size_t log_read(uint32_t *from, char *dst, size_t max);
size_t trames_read(uint32_t *from, uint8_t *dst, size_t max);      // trames et evenements, binaire
size_t liaison_json(char *b, size_t max);
size_t cap_read(uint32_t from, char *dst, size_t max);
void net_init(void);
void net_poll(void);
bool net_config_char(int c);        // lit une ligne de configuration recue par USB
void net_status(void);
void net_scan(void);
