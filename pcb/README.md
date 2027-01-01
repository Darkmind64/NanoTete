# Carte NanoTete v1.1

![Carte](../docs/images/pcb.png)

Une carte deux couches de 100 × 61 mm, tout en composants traversants, qui remplace le montage volant. Même brochage que [Matériel](../docs/MATERIEL.md), avec quatre témoins lumineux en plus. Il faut le firmware 2.21 ou plus récent pour les témoins.

> ⚠️ **Aucun exemplaire n'a encore été fabriqué.** Le routage et la correspondance entre le schéma et la carte sont contrôlés par KiCad, mais pas les dimensions de tes modules : fais l'essai avec le gabarit avant de commander.

| Fichier | Contenu |
|---|---|
| `NanoTete_gerbers.zip` | à envoyer au fabricant : 2 couches, 1,6 mm, cuivre 35 µm |
| `NanoTete.kicad_pro` | le projet, pour KiCad 7 ou plus récent |
| `schema.pdf`, `nomenclature.csv` | le schéma, la liste des composants |
| `gabarit_echelle_1.pdf` | la carte à l'échelle 1, à imprimer |

## Avant de commander

Imprime le gabarit à 100 %, sans ajustement à la page : la règle doit mesurer 100 mm. Puis pose tes pièces dessus.

1. **Modules MAX485** : 41 mm entre les deux rangées de broches (40,5 à 41,5 acceptés). Leurs broches doivent sortir vers le bas.
2. **Prise DIN** : les trous sont ceux d'une embase SDS-50J. Les autres modèles diffèrent souvent.
3. **Module microSD**, si tu en mets un : 3,3 V, broches dans l'ordre GND, 3V3, MISO, MOSI, SCK, CS.

## Ce qu'il faut monter

| Partie | Repères |
|---|---|
| Base | A1, M1, M2, R1 à R6, C4 |
| Ligne | J1 (prise DIN) et/ou J2 (bornier) |
| Témoins | D1 à D4, R13 à R16 |
| Carte SD, facultatif | J3, C3 |
| Mémoires I2C, facultatif | U3, puis U4, avec R11, R12 et C5 |
| À laisser vide | R7, R8 (polarisation de l'horloge), U1, U2, C1, C2, R9, R10 |

U1, U2, C1, C2, R9 et R10 servent à monter des puces MAX485 en boîtier DIP **à la place** des modules M1 et M2, jamais en plus.

Commence par les résistances, puis les supports et les condensateurs, et finis par les prises, les modules et le Pico.

- **LED** : la patte courte, côté plat, va dans la pastille carrée.
- **C4** : la patte longue va du côté marqué +.
- **Pico** : le port USB vers le bord de la carte, l'antenne du côté de l'échancrure.

## Les témoins

| Témoin | Couleur | Signification |
|---|---|---|
| MARCHE | verte | la carte est alimentée |
| RECEP. | jaune | une trame valide est arrivée |
| EMISS. | rouge | le Pico a parlé |
| PRET | verte | fixe : répond aux postes ; clignotant : tête coupée ou occupée |

## Premier essai

Avant de brancher un Thomson, alimente la carte seule et mesure par rapport à la masse :

- DE des deux modules : moins de 0,8 V ;
- GP2 et GP3 : moins de 3,6 V.

Ensuite, éteins tout, branche la ligne, et n'oublie pas le [bouchon](../docs/MATERIEL.md#la-prise-nanoréseau) à l'autre bout du câble.
