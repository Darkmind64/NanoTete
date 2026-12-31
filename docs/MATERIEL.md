# Matériel

> Montage maison réalisé et utilisé avec un TO7/70. **Fais tout hors tension**, et relis le câblage avant le premier essai.

## Composants

| Quantité | Pièce | Remarque |
|---|---|---|
| 1 | Raspberry Pi Pico 2 W | |
| 2 | Module MAX485 (les petits modules bleus) | un pour les données, un pour l'horloge |
| 2 | Résistance 1 kΩ | sorties RO vers le Pico |
| 2 | Résistance 2,2 kΩ | idem, vers la masse |
| 1 | Résistance 680 Ω | maintient l'émission coupée au démarrage |
| 2 | Résistance 100 Ω + 1 de 1 kΩ | bouchon de fin de ligne |
| 2 ou plus | Fiche DIN 5 broches mâle (180°) | |
| | Câble à deux paires torsadées, plus une masse | un câble réseau convient |

## Câblage

![Schéma](images/cablage.svg)

| Pico 2 W | Vers |
|---|---|
| VBUS (broche 40) | VCC des deux modules (5 V) |
| GND (broche 3) | GND **et RE** des deux modules, masse de la ligne |
| GP2 (broche 4) | RO du module *données*, à travers 1 kΩ ; 2,2 kΩ entre GP2 et la masse |
| GP3 (broche 5) | RO du module *horloge*, à travers 1 kΩ ; 2,2 kΩ entre GP3 et la masse |
| GP4 (broche 6) | DI du module *données* |
| GP5 (broche 7) | DI du module *horloge* |
| GP6 (broche 9) | DE des **deux** modules ; 680 Ω vers la masse |

**Pourquoi ces résistances ?**
- Les modules sortent du 5 V, le Pico travaille en 3,3 V : chaque pont 1 kΩ / 2,2 kΩ abaisse le signal. **Ne les saute pas.**
- Les modules bleus tirent souvent DE vers le 5 V : sans les 680 Ω, le Pico parlerait sur la ligne avant même d'avoir démarré. Tension correcte sur DE au repos : moins de 0,8 V (0,6 V mesuré).
- RE est relié à la masse, donc les modules écoutent en permanence. Sur certains modules, RE et DE sont reliés entre eux ou à leur résistance : sépare-les.

## La prise nanoréseau

| Broche DIN | Signal |
|---|---|
| 1 | données A |
| 4 | données B |
| 3 | horloge A |
| 5 | horloge B |
| 2 | masse |

Fie-toi aux **numéros gravés** sur la prise, pas à un dessin vu d'un côté ou de l'autre. Données sur une paire torsadée, horloge sur l'autre.

**Le bouchon.** À l'extrémité opposée au Pico, dans la dernière prise : 100 Ω entre 1 et 4, 100 Ω entre 3 et 5, 1 kΩ entre 5 et 2. Côté Pico, les modules bleus portent en général déjà leur résistance de 120 Ω.

## Interrupteurs du boîtier

Réglages utilisés ici, à confirmer avec la notice de ton boîtier (les modèles varient) :

| Poste | OFF | ON |
|---|---|---|
| TO7/70, poste n° 1 | 1 et 7 | les autres |
| MO5, poste n° 2 | 2 | les autres |

Interrupteurs 1 à 5 : numéro du poste en binaire (OFF = 1, le n° 1 vaut 1, le n° 5 vaut 16). 6 : sans effet. 7 : OFF pour un TO7, ON pour un MO5. 8 : toujours ON.

Chaque poste doit avoir un numéro différent, de 1 à 31. Le 0 est le serveur.
