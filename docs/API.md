# Commandes HTTP du Pico

Les `GET` sont libres. Les `POST` demandent l'en-tête `X-NanoTete` (n'importe quelle valeur), qui empêche un autre site web de commander le Pico à travers ton navigateur. Seul `/ota` demande la clé de `cle.txt`, dans l'en-tête `X-Cle`, jamais dans l'adresse.

Réponses : `200` ; `403` en-tête absent, ou clé fausse pour `/ota` ; `409` refus, avec le code d'erreur nanoréseau dans le corps ; `503` occupé, à réessayer.

## Lire

| Adresse | Donne |
|---|---|
| `/etat` | version, heure, WiFi, essai en cours, emplacement (JSON) |
| `/suivi?n=` | postes et événements depuis le n° `n` (JSON) |
| `/disques` | lecteurs, disquettes, fichiers, place libre (JSON) |
| `/fichier?d=&f=&o=` | 64 Ko au plus du fichier `f` de la disquette `d`, à partir de l'octet `o` ; en-tête nanoréseau compris |
| `/impressions`, `/impression?f=&o=` | listings reçus, contenu précédé de 16 octets d'attributs |
| `/tableau` | messagerie (JSON) |
| `/log?n=` | journal des trames ; la suite est dans l'en-tête `X-Suite` |

## Agir

| Adresse | Effet |
|---|---|
| `/fichier?d=&f=&o=` | écrit le corps de la requête ; `o` : ajoute à la suite, doit valoir la taille actuelle |
| `/suppr?d=&f=`, `/renomme?d=&f=&n=` | supprime, renomme |
| `/protege?d=&f=&l=1` | lecture seule (`l=0` : lève) |
| `/disque?d=`, `/ote?d=` | crée, jette une disquette |
| `/monte?l=&d=` | met la disquette `d` dans le lecteur `l` (1 : A) ; `d` vide : l'enlève |
| `/mode?t=1` | les fichiers créés seront temporaires |
| `/imprime?d=&f=&m=&x=&i=` | imprime ; `m` mode, `x` exemplaires, `i` imprimante |
| `/suppr_imp?f=` | jette un listing |
| `/tableau`, `/message?p=` | ligne du serveur ; texte sur l'écran du poste `p` |
| `/programme?p=&d=&f=`, `/module?p=&d=&f=` | lance un programme, un langage |
| `/ecran?p=` | copie d'écran : 8000 octets de forme, 8000 de couleur |
| `/tele?p=&m=&c=`, `/stop?p=` | prise en main ; arrêt du programme |
| `/cmd?c=` | commande d'une lettre, comme en USB ; `0` arrête le réseau, `1` le relance |
| `/ota` | mise à jour du firmware, avec les en-têtes `X-Cle` et `X-Crc32` |
| `/formate` | reformate les disquettes, **seulement** si elles sont illisibles |

Exemple :

```powershell
$h = @{ 'X-NanoTete' = '1' }
Invoke-WebRequest 'http://nanotete.local/programme?p=1&d=RESEAU&f=HORLOGE.BAS' -Method Post -Headers $h -UseBasicParsing
```
