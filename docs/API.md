# Commandes HTTP du Pico

Les `GET` sont libres. Les `POST` demandent l'en-tête `X-NanoTete` (n'importe quelle valeur), qui empêche un autre site web de commander le Pico à travers ton navigateur. Seul `/ota` demande la clé de `cle.txt`, dans l'en-tête `X-Cle`, jamais dans l'adresse.

Réponses : `200` ; `403` en-tête absent, ou clé fausse pour `/ota` ; `409` refus, avec le code d'erreur nanoréseau dans le corps ; `503` occupé, à réessayer.

## Lire

| Adresse | Donne |
|---|---|
| `/etat` | version, heure, WiFi, essai en cours, emplacement, témoins allumés (1 réception, 2 émission, 4 prêt) (JSON) |
| `/suivi?n=` | postes et événements depuis le n° `n` (JSON) |
| `/disques` | lecteurs, disquettes, fichiers, place libre (JSON) |
| `/fichier?d=&f=&o=` | 64 Ko au plus du fichier `f` de la disquette `d`, à partir de l'octet `o` ; en-tête nanoréseau compris |
| `/impressions`, `/impression?f=&o=` | listings reçus, contenu précédé de 16 octets d'attributs |
| `/tableau` | messagerie (JSON) |
| `/reglages` | réglages : `nom: [valeur, défaut, minimum, maximum]` (JSON) |
| `/historique` | lignes de 20 octets, petit-boutiste : jour × 24 + heure (4), poste, machine, délai (2), ordres (4), sans écho, sans acquit, bloc illisible, déconnexion (2 chacun) |
| `/sauvegardes` | état et liste des sauvegardes (JSON) |
| `/liaison` | compteurs de qualité par poste, état de l'analyseur : 0 vide, 1 armé, 2 prêt, 3 attend un raté (JSON) |
| `/trames?n=` | trames depuis le n° `n`, petit-boutiste : suite (4), heure en µs (4), puis heure (4), longueur (2), drapeaux (1 émise, 2 contrôle juste, 4 inversée, 8 événement, 16 poste émulé), octets gardés (1), 64 octets au plus |
| `/brut?n=` | capture de l'analyseur, 32768 octets : 4 relevés par octet, bit 0 données, bit 1 horloge, 5 MHz |
| `/emul.js` | le programme du poste émulé |
| `/log?n=` | journal des trames ; la suite est dans l'en-tête `X-Suite` |

## Agir

| Adresse | Effet |
|---|---|
| `/fichier?d=&f=&o=` | écrit le corps de la requête ; `o` : ajoute à la suite, doit valoir la taille actuelle |
| `/suppr?d=&f=`, `/renomme?d=&f=&n=` | supprime, renomme |
| `/protege?d=&f=&l=1` | lecture seule (`l=0` : lève) |
| `/disque?d=&x=`, `/ote?d=` | crée (`x=1` : sur l'extension), jette une disquette |
| `/reglages?nom=valeur&…` | change des réglages ; `essai=1` : jusqu'au redémarrage seulement ; `defaut=1` : part des valeurs d'usine |
| `/deplace?d=&debut=1` | déplace une disquette entre le Pico et l'extension, un fichier par appel ; rend le nombre restant, à rappeler avec `debut=0` jusqu'à 0 |
| `/sauve`, `/jette?d=` | lance une sauvegarde ; jette celle du nom donné |
| `/rend?d=&f=` | restaure la disquette `f` depuis la sauvegarde `d`, un fichier par appel ; le corps porte le dernier fichier rendu, la réponse le suivant, vide à la fin |
| `/ext_monte`, `/ext_formate` | cherche l'extension ; la prépare en **effaçant tout** |
| `/monte?l=&d=` | met la disquette `d` dans le lecteur `l` (1 : A) ; `d` vide : l'enlève |
| `/mode?t=1` | les fichiers créés seront temporaires |
| `/imprime?d=&f=&m=&x=&i=` | imprime ; `m` mode, `x` exemplaires, `i` imprimante |
| `/suppr_imp?f=` | jette un listing |
| `/tableau`, `/message?p=` | ligne du serveur ; texte sur l'écran du poste `p` |
| `/programme?p=&d=&f=`, `/module?p=&d=&f=` | lance un programme, un langage |
| `/ecran?p=` | copie d'écran : 8000 octets de forme, 8000 de couleur |
| `/tele?p=&m=&c=`, `/stop?p=` | prise en main ; arrêt du programme |
| `/poste?p=` | consigne d'un poste émulé : longueur (1), consigne, données ; rend les opérations à faire (`W` page, adresse (2), longueur (2), données ; `C` longueur, consigne). Corps vide : signe de vie ; `fin=1` : départ |
| `/cmd?c=` | commande d'une lettre, comme en USB ; `0` arrête le réseau, `1` le relance, `a` arme l'analyseur, `r` l'arme pour le prochain raté, `z` remet les compteurs à zéro, `R` redémarre |
| `/ota` | mise à jour du firmware, avec les en-têtes `X-Cle` et `X-Crc32` |
| `/formate` | reformate les disquettes, **seulement** si elles sont illisibles |

Exemple :

```powershell
$h = @{ 'X-NanoTete' = '1' }
Invoke-WebRequest 'http://nanotete.local/programme?p=1&d=RESEAU&f=HORLOGE.BAS' -Method Post -Headers $h -UseBasicParsing
```
