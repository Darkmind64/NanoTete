# Utilisation

La page <http://nanotete.local/> est ouverte à **tout ton réseau local**, sans mot de passe : qui s'y connecte peut lire et effacer les disquettes, imprimer et commander les postes. Ne la rends pas accessible depuis Internet.

## La page web

Le poste choisi dans la colonne de gauche vaut pour toutes les pages. Sur un téléphone, la navigation passe en bas de l'écran.

### Postes
![Postes](images/web_postes.png)

Une vignette par machine : son numéro, ce qu'elle fait tourner, et un point vert (en marche), orange (transfert) ou rouge (erreur). Les vignettes rapetissent quand les postes sont nombreux. Un poste émulé est relié au câble par des pointillés.

Clique une vignette pour choisir le poste ; un double-clic prend la main. Le panneau donne le détail et les commandes : **Voir l'écran** prend une copie, **Suivre** la rafraîchit, **Menu** renvoie le poste au menu du nanoréseau. **Voir tous les écrans** les lit l'un après l'autre, sauf ceux qui chargent un fichier ; **Masquer les écrans** revient aux vignettes.

Dessous, l'activité du réseau, que tu peux limiter au poste choisi ou aux échecs.

### Console serveur
![Serveur](images/web_serveur.png)

Les écrans et les touches sont ceux du logiciel serveur 3.3 :

| Touche | Effet |
|---|---|
| première lettre, flèches, espace | choisir un menu |
| Entrée | valider |
| Tab | abandonner la commande en cours |
| Échap | revenir au menu général |

Un nom sans lecteur est cherché sur le disque par défaut, affiché en bas (`d:B`) : pour diffuser le BASIC, tape `A:BASIC`. Dans le catalogue, `/P` donne les tailles et les dates ; dans la protection d'écriture, `/C` demande confirmation pour chaque fichier.

Trois choses diffèrent de l'époque : on change de disquette en tapant son nom, l'extension `.TO7` ou `.MO5` est ajoutée selon le poste, et F2 montre les échanges en direct.

L'écran du PC d'autrefois. Clique dedans, puis tape l'initiale d'un menu ou utilise les flèches ; Entrée valide, Échap revient.

| Menu | Rôle |
|---|---|
| CATALOGUE | Liste une disquette. Filtre : `B:*.BAS`. `/P` pour le détail |
| FICHIERS | Mode temporaire ou définitif, suppression des temporaires, protection en écriture |
| DIFFUSION | Envoie un programme ou un langage à un poste ou à tous |
| SYSTEME | Disque par défaut, changement de disquette, état du réseau |
| IMPRESSION | Imprime un fichier, gère la file d'attente |
| QUITTER | **Arrête vraiment le réseau** et donne une invite de commandes |

À l'invite : `DIR`, `TYPE`, `COPY`, `REN`, `DEL`, `A:` à `J:`, `HELP`, et `NR` pour relancer le réseau. **F2** affiche en direct ce que demandent les postes.

### Prise en main
![Prise en main](images/web_main.png)

L'écran du **TO7/70** ou du **MO5** et ton clavier à la place du sien. Compte environ 20 touches par seconde. « Arrêter le programme » équivaut à CNT-C. Le poste est un peu ralenti pendant ce temps ; choisis « Écran lent » pour un jeu.

### Poste émulé
![Poste émulé](images/web_emul.png)

Un TO7/70 ou un MO5 qui tourne dans le navigateur et travaille avec le serveur comme un vrai : menu, BASIC, fichiers, messagerie, jeux à deux. Une seule vraie machine suffit donc pour essayer un programme à plusieurs postes.

1. **Copie d'abord les mémoires mortes** de ta machine : allume-la, laisse-la au menu du nanoréseau (TO7/70 : cartouche BASIC en place), choisis-la et clique « Copier depuis ce poste ». NanoTete ne les fournit pas. Elles restent dans ce navigateur ; « Enregistrer dans un fichier » permet de les reprendre ailleurs, pour ton usage seulement.
2. Choisis la machine et un numéro libre, puis « Allumer ». Sur le TO7/70, tape `1` pour le BASIC.

Échap arrête le programme, Ctrl+V colle un texte. Pour allumer un autre poste, change de numéro : plusieurs peuvent tourner ensemble. Les pages Classe et Prise en main les commandent aussi, depuis ce navigateur seulement.

« Ouvrir dans une fenêtre » donne au poste sa propre fenêtre. Il continue à vitesse normale quand tu changes de page ou d'onglet, ou que tu fermes l'un d'eux, **tant qu'une page ou une fenêtre de NanoTete reste ouverte** dans ce navigateur. Tout fermer éteint les postes. Dans un navigateur sans travailleur partagé, le poste s'arrête avec son onglet et la fenêtre séparée n'est pas proposée.

Limites : pas de liaison directe entre postes (`NODE:` et `CLONE` rendent une erreur), ni crayon optique, ni manettes. Le poste ne passe pas par le câble : il ne dit rien de la qualité de la ligne. Ses échanges figurent dans Technique, Trames, avec la mention « émulé » : ce sont les trames qu'un vrai poste aurait échangées, sans durées ni répétitions.

### Classe
![Classe](images/web_classe.png)

Tous les écrans côte à côte, rafraîchis à tour de rôle. Décoche les postes à laisser tranquilles, puis lance un programme, arrête-le, ou affiche un message. Un poste resté au menu reçoit d'abord le BASIC. Clique un écran pour prendre la main. Avec beaucoup de postes, coupe « Écrans en direct » : chaque lecture ralentit un peu le poste.

### Programmer
![Programmer](images/web_programmer.png)

Un éditeur pour les programmes BASIC, avec accents, renumérotation, et **Enregistrer et lancer** sur le poste de ton choix. Les programmes protégés par leur éditeur (`SAVE ,P`) se lancent mais ne s'ouvrent pas : la protection est respectée.

### Disquettes
![Disques](images/web_disques.png)

Choisis la disquette de chaque lecteur, dépose des fichiers à la souris :

| Tu déposes | Il se passe |
|---|---|
| un `.BAS`, un `.TXT`, des données | converti au format nanoréseau si besoin |
| une image (photo, dessin) | convertie en `.MAP` 16 couleurs pour le TO7/70 |
| une disquette `.360`, `.img`, `.ima` | recopiée dans une nouvelle disquette |
| une sauvegarde `.zip` | restaurée |

**Modifier** ouvre un programme BASIC dans l'éditeur, ou un fichier de texte sur place. **Créer le menu** fabrique `MENU.DAT` et `DEPART.BAS` pour la disquette affichée. **Tout sauvegarder** télécharge un `.zip`.

### Messages, Impressions
Le tableau partagé par les postes, l'envoi d'un texte à l'écran d'un poste, et les listings reçus.

### Technique
![Analyseur logique](images/web_analyseur.png)

![Trames](images/web_trames.png)

![Historique (données d’exemple)](images/web_historique.png)

- **Liaison** : pour chaque poste, la part d'ordres répétés, leurs causes, les délais de réponse et un historique. « Tester la liaison » lit dix fois l'écran du poste choisi.
- **Historique** : le taux d'ordres répétés, heure par heure, avec une comparaison d'une semaine à l'autre. Le Pico note ces chiffres toutes les demi-heures et en garde plusieurs mois.
- **Trames** : chaque échange en une ligne claire. Ouvre-le pour voir ses trames, puis clique une trame pour voir ses octets un par un.
- **Analyseur logique** : 26 ms d'horloge et de données, à 5 millions de relevés par seconde, avec les trames décodées et des mesures. Il peut attendre le prochain raté et se figer dessus. L'export `.vcd` s'ouvre dans PulseView ou GTKWave.
- **Légende** : le sens des sigles (MCAPI, MCOK…) et le déroulement d'un échange.
- **Journal brut** : le texte d'origine, aussi visible en USB avec `moniteur.ps1`.

### Paramètres
![Paramètres](images/web_parametres.png)

- **Liaison** : front d'horloge, vitesse, délais, nombre d'essais… « Essayer sans garder » applique jusqu'au prochain redémarrage. « Chercher les limites d'un réglage » essaie plusieurs valeurs sur un poste et montre où les ratés commencent.
- **Général** : nom sur le réseau, heure légale, démarrage, voyant.
- **Stockage** : [carte SD ou mémoires I2C](MATERIEL.md#extension-de-stockage-facultative). Une fois l'extension prête, la page Disquettes permet d'y créer ou d'y déplacer des disquettes, et le Pico peut y **sauvegarder** tout seul les siennes, chaque jour, semaine ou mois. Restaurer remet les fichiers de la date choisie ; ceux créés depuis restent en place.
- **Affichage** : couleurs claires ou sombres, page d'ouverture. Ces choix restent dans le navigateur.
- **Entretien** : export et import des réglages, réglages d'usine, redémarrage.

## Sur le TO7/70

La disquette `RESEAU` contient :

| Programme | Rôle |
|---|---|
| `DEPART` | le menu, lancé automatiquement |
| `IA` | poser une question à une IA (relais) |
| `INFOS` | météo, actualités, agenda (relais) |
| `MESSAGE` | messagerie entre postes et serveur |
| `SERPENT` | un jeu, avec scores partagés |
| `NAVALE` | bataille navale, contre un autre poste ou contre la machine |
| `QUIZ` | dix questions, seul ou à plusieurs postes |
| `VOIR` | affiche les images `.MAP` |
| `REPERT` | un répertoire téléphonique partagé (fichier indexé) |
| `HORLOGE` | une horloge à aiguilles, à l'heure du réseau |

En BASIC, le réseau s'utilise comme des lecteurs de disquettes :

```basic
DIR "1:"                  catalogue ; "0:" est le lecteur A, "1:" le B (par défaut), "2:" le C...
SAVE "ESSAI"              enregistre sur le lecteur par défaut
LOAD "ESSAI",R            charge et lance
OPEN "O",1,"NOTES.DAT"    fichier de données
LIST "SPOO:"              imprime le programme sur le serveur
OPEN "O",1,"SPOO:"        imprime depuis un programme
OPEN "O",1,"SPOO:(80,2)1" 80 colonnes, 2 exemplaires, imprimante 1 (papier, par le relais)
OPEN "W",1,"FICHES.DAT"   fichier à accès direct, lecture et écriture ("R" : lecture seule)
SYSTEM                    retour au menu du nanoréseau
```

## Les jeux à plusieurs

Lance le même programme sur chaque poste : les joueurs se trouvent tout seuls, TO7/70 et MO5 mélangés.

![Bataille navale et quiz](images/jeux.png)

**NAVALE** : place ta flotte avec les flèches, Espace pour tourner, Entrée pour poser, ou `A` pour un placement au hasard. Ensuite, chacun tire à son tour. Rouge : touché ; bleu clair : à l'eau.

**QUIZ** : chacun donne son prénom, puis l'un des joueurs appuie sur Entrée quand tout le monde est dans la liste. Une bonne réponse vaut de 50 à 150 points selon la vitesse. Si un poste s'éteint, la partie continue sans lui après une quarantaine de secondes.

Pour ajouter tes questions, clique sur **Modifier** à côté de `QUIZ.DAT`, dans la page **Disquettes**. Une ligne par question, la bonne réponse en premier, quatre réponses au plus de 34 caractères :

```
Quel fleuve traverse Paris ?;La Seine;La Loire;Le Rhône;La Garonne
```

Il en faut au moins dix pour une partie complète ; le jeu en tire dix au hasard et mélange les réponses.

## LOGO sur MO5

Il faut la cartouche de 64 Ko et les fichiers `LOGO.MO5` et `LOGORAM.MO5` sur la disquette SYSTEME (`systeme.py nr33.zip` les installe). Choisis B dans le menu.

```
SAUVE "CARRE [CARRE]     enregistre la procédure CARRE dans CARRE.LOG
RAMENE "CARRE            la relit
CATALOGUE                liste les fichiers
LECTEUR 1                passe au lecteur B: (0 : A:)
SYSTEME                  retour au menu du nanoréseau
```

Au démarrage, LOGO lit `DEPART.LOG` sur A:, qui passe la main à celui de B:.

## LSE sur MO5

Il faut la cartouche de 64 Ko et `LSE.MO5` sur la disquette SYSTEME. Choisis C dans le menu.

Une commande se tape en **deux lettres, puis Entrée** : LSE écrit le mot entier et attend la suite, à valider aussi par Entrée. `LI 1` sur une seule ligne est refusé.

| Lettres | Suite à donner | Effet |
|---|---|---|
| `BO` | | BONJOUR : ouvre la session. Avant, tout répond `???` |
| `LI` | `*`, `10` ou `10 A 40` | liste le programme |
| `EX` | `10` | exécute à partir de la ligne 10 |
| `EF` | `10 A 40` | efface des lignes |
| `RA` | `ESSAI` | enregistre un nouveau programme, `ESSAI.LSP` |
| `RE` | `ESSAI` | l'enregistre par-dessus l'ancien |
| `AP` | `ESSAI` | le charge |
| `LA` | `ESSAI` | le charge et l'exécute |
| `SU` | `ESSAI.LSP` | le supprime ; l'extension est obligatoire |
| `TA` | `*` ou `*.LSP` | liste les fichiers |
| `AU` | | AU REVOIR : ferme la session, sans quitter LSE |

Une ligne qui commence par un numéro entre dans le programme ; une ligne qui commence par `?` est calculée tout de suite (`?2+3`). L'affectation s'écrit avec `_`.

```
10 CHAINE N
20 N_'LSE';X_42
30 GARER N,1,'NOTES'
40 GARER X,2,'NOTES'
50 CHARGER N,1,'NOTES'
60 CHARGER X,2,'NOTES'
70 FAIRE 80 POUR I_1 JUSQUA 3
80 AFFICHER [U,X,U,/] N,I
90 TERMINER
```

`GARER` et `CHARGER` écrivent et lisent des fiches numérotées dans un fichier de données, ici `NOTES.LSD`.

| Erreur | Cause |
|---|---|
| `???` | session fermée, ou ligne mal écrite |
| `C 65` | commande et suite tapées sur la même ligne |
| `F 3` | le fichier existe déjà : `RE` au lieu de `RA` |
| `F 4` | aucun fichier trouvé |
| `F 21` | nom absent ou incomplet |

Au démarrage, LSE exécute `DEPART.LSP` s'il existe, et la session est alors déjà ouverte. Celui qui est fourni rappelle les commandes.

Pour revenir au menu du nanoréseau, utilise **Retour au menu** dans la page web.

## Sauvegarder et restaurer

- `sauvegarde.ps1` copie toutes les disquettes dans `sauvegardes`, et ne garde que ce qui a changé.
- Pour restaurer, dépose le `.zip` dans l'onglet **Disques**.

## Le relais, sur le PC

Un petit programme Python, facultatif, qui relie le Pico au monde moderne. Il lui faut Python 3 sur un PC Windows allumé, et rien d'autre à installer.

```powershell
.\installe-relais.ps1            # démarre maintenant et à chaque ouverture de session
.\installe-relais.ps1 -Retire    # l'enlève
```

- **IA** : installe [Ollama](https://ollama.com) et un modèle, par exemple `ollama pull gemma4:12b`. Tape ta question dans le programme `IA` ; `NOUVEAU` change de sujet. Tout reste sur ton PC. Une IA se trompe parfois : vérifie ce qui compte.
- **Météo** : programme `INFOS`, choix 4 pour donner ta ville. Données : [Open-Meteo](https://open-meteo.com).
- **Actualités** : les titres d'un flux RSS, franceinfo par défaut.
- **Agenda** : `agenda.ps1` demande l'adresse iCal secrète de ton agenda. Elle est écrite en clair dans `relais.json` : ne partage pas ce fichier.
- **Impressions** : chaque listing devient un PDF dans le dossier `impressions`. Sur l'imprimante réseau n° 1, 2 ou 3, il sort **aussi sur papier**, sur l'imprimante par défaut de Windows ; la n° 0 fait seulement le PDF.

Réglages, dans `relais.json`, à côté du dossier `nanotete` :

| Clé | Sens |
|---|---|
| `modele`, `ollama` | modèle et adresse d'Ollama |
| `ville`, `lat`, `lon` | remplis par le choix 4 du programme `INFOS` |
| `actus` | adresse du flux RSS |
| `agenda` | rempli par `agenda.ps1` |
| `imprimante` | nom d'une imprimante Windows ; vide : celle par défaut |
| `pdf` | `false` pour ne plus faire de PDF |

Journal : `relais.log`.
