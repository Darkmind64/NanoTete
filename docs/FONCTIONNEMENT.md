# Fonctionnement

Résumé de ce qui a été compris et mis en œuvre, d'après le manuel technique du nanoréseau, la thèse de P. Loosfelt, l'observation du logiciel serveur d'origine et les essais sur un TO7/70. Cette page peut contenir des erreurs d'interprétation.

```mermaid
flowchart LR
    T["TO7/70 et son boîtier"] <-->|"ligne à 500 kbit/s"| M["2 modules MAX485"]
    M <--> C1
    subgraph P["Pico 2 W"]
        C1["Cœur 1 : ligne, protocole, fichiers"] <--> F[("Flash : disquettes")]
        C1 <--> C0["Cœur 0 : USB, WiFi, page web"]
    end
    C0 <-->|"HTTP"| N["Navigateur"]
    C0 <-->|"HTTP"| R["Relais PC (facultatif)"]
    R --> I["Ollama, Internet, imprimante"]
```

## La ligne

Deux paires différentielles RS-485 : les **données** et l'**horloge**, fournie par celui qui parle. 500 kbit/s, un seul émetteur à la fois.

- Format HDLC : fanion `7E`, insertion d'un zéro après cinq uns, contrôle CRC-16.
- La réception est faite par un bloc PIO du Pico : un bit par front d'horloge, rangé par DMA dans un anneau de 32 Ko. Le logiciel cherche les trames dans cet anneau.
- Le Pico se relit pendant qu'il émet, et oublie ce qu'il vient de dire.

### Le bon front d'horloge

Chaque bit est posé sur un front d'horloge et lu sur l'autre, au milieu du bit. Jusqu'à la 2.13, le Pico se trompait de front : la donnée changeait à moins de 0,2 µs de l'instant où elle était lue, des deux côtés. Cela fonctionnait presque toujours, mais sans marge. L'analyseur logique de la page l'a montré ; depuis la 2.14, il reste 1 µs avant et après.

### Les délais mesurés

Sur un TO7/70 et un MO5 reliés ensemble, mesurés avec « Chercher les limites d'un réglage » :

| Réglage | Zone sans raté | Au-delà |
|---|---|---|
| Silence avant un ordre | au moins 200 µs | quelques répétitions de 100 à 160 µs, un ordre sur trois à 90 µs |
| Délai entre l'écho et la trame | 10 à 170 µs | un ordre sur trois à 200 µs |
| Vitesse d'émission du Pico | 250 à 500 kbit/s | |
| Fanions d'ouverture | 2 à 16 | |

Une trame : `[destinataire] [contrôle] [expéditeur] [données…] [CRC]`

| Contrôle | Sens |
|---|---|
| `F0 + longueur/4` | appel initial, suivi d'une consigne |
| `90` | prise en charge |
| `A0` | mise en attente |
| `D0 + longueur/4` | consigne vers un poste en attente |
| `80 + n` / `B0 + n` | « reçois » / « émets » le bloc n |
| `E0 + n` | acquit |
| `C0` | déconnexion |

L'**écho** est la particularité du système : avant une trame longue, le destinataire répond par une salve d'horloge sans données, qui prouve qu'il est prêt. Ses délais sont serrés (de l'ordre de 100 µs), d'où le cœur entièrement consacré à la ligne. Après sa consigne, le TO7 n'attend notre `90` qu'environ 450 µs : tout le code de la ligne est donc en mémoire vive, jamais ralenti par une lecture de la flash.

Quand le serveur s'adresse à un poste (écran, clavier), il termine par une petite consigne qui remet à zéro le témoin `$5F59` du boîtier TO7. Sans elle, si le poste préparait lui-même une demande, il enverrait la consigne du serveur à la place de la sienne.

### Un poste démarre
1. Il appelle le serveur et envoie la **signature** du langage présent dans sa machine.
2. Le serveur la cherche dans `NR3.DAT` et envoie le module correspondant, en général `MENU.TO7`.
3. Le menu demande `BASIC.TO7` : le serveur l'écrit par blocs dans la mémoire du poste, puis le lance.
4. Le BASIC lit `DEPART.BAS` sur le lecteur B.

### Le serveur appelle un poste
Il peut le mettre en attente, lire ou écrire sa mémoire, et y faire exécuter quelques octets. C'est ainsi que marchent l'envoi de messages, la diffusion de programmes, la copie d'écran et la prise en main. La numérotation des blocs commence à 0 dans ce sens.

### La prise en main
- **Écran** : lecture des pages forme et couleur, ligne par ligne, en priorité celles qui changent.
- **Clavier** : le caractère est déposé dans `$6072`, que le moniteur consulte avant de lire le clavier (`$205D` sur MO5).
- **Arrêt d'un programme** : le crochet `$6294` du BASIC est détourné environ 60 ms vers le traitement de CNT-C, puis remis en place. Sur MO5, c'est la routine de lecture du texte (`$21AC`, en RAM) qui est détournée de la même façon.

Le serveur vérifie d'abord que le moniteur est bien celui d'un TO7/70 ou d'un MO5, et refuse sinon.

## Les services rendus aux postes

- **SYSFIC** (fichiers) : heure, identification, catalogue, création, ouverture, lecture, écriture, fermeture, réservation, suppression, renommage, copie, attributs, tableau commun, fichiers indexés.
- **SPOOL** (impression) : liste, suppression, impression d'un fichier.

Un fichier garde son en-tête nanoréseau de 128 octets, comme sur les disquettes d'origine : tu peux donc échanger des fichiers avec un vrai serveur.

## La mémoire flash (4 Mo)

| Début | Fin | Contenu |
|---|---|---|
| 0 | 16 Ko | le gardien |
| 16 Ko | 640 Ko | firmware, emplacement A |
| 640 Ko | 1264 Ko | firmware, emplacement B |
| 1,25 Mo | 2 Mo | disquettes, blocs 496 à 687 |
| 2 Mo | 3,94 Mo | disquettes, blocs 0 à 495 |
| `0x3F0000` | | WiFi et clé |
| `0x3F1000` | `0x3F2FFF` | journal du gardien |
| `0x3F3000` | | réglages |

Les disquettes sont des dossiers d'un système de fichiers [littlefs](https://github.com/littlefs-project/littlefs), conçu pour survivre aux coupures de courant. L'ordre des blocs vient de l'histoire du projet : l'espace a été agrandi sans déplacer l'existant.

Le mot de passe WiFi et la clé sont stockés **en clair** dans la flash : quelqu'un qui a le Pico en main peut les lire.

## Le retour automatique

Le **gardien** est un petit programme lancé avant le firmware. Il choisit l'emplacement et le présente à l'adresse habituelle grâce à la traduction d'adresses du RP2350.

1. Une mise à jour s'écrit dans l'emplacement **inutilisé**. L'ancien firmware n'est jamais modifié.
2. Contenu vérifié (CRC), le Pico redémarre dessus, à l'essai.
3. Après 25 s avec le WiFi, la page et la ligne en marche, il est confirmé.
4. S'il se fige, le chien de garde redémarre le Pico. Après 3 essais, le gardien revient à l'ancien.

## Le relais

Le programme du TO7 écrit `IAQxx.DAT` (xx : numéro du poste) : le service demandé, puis le texte. Le relais voit passer l'écriture dans le journal du Pico, lit le fichier, prépare la réponse en lignes de 38 caractères et dépose `IARxx.DAT`. Le TO7, qui vérifie toutes les secondes environ, l'affiche et l'efface.
