// Modules systeme de secours integres au firmware (menus, BASIC reseau, NRDOS). Aucun dans la version publiee : ils appartiennent a
// leurs auteurs, et se lisent sur la disquette du lecteur A. `systeme.py --firmware` fabrique files_prive.h pour un usage personnel.
#pragma once
#include <stdint.h>
typedef struct { char nom[12]; const uint8_t *data; uint32_t taille; } fichier_t;
#if __has_include("files_prive.h") && !defined(SANS_PRIVE)
#include "files_prive.h"
#define NR3_TAILLE sizeof NR3_DAT
#else
#define NB_FICHIERS 0
static const fichier_t FICHIERS[1];
static const uint8_t NR3_DAT[1];
#define NR3_TAILLE 0
#endif
