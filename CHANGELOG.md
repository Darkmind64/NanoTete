# Versions

## 2.21
- **Carte imprimée** v1.1, dans [pcb/](pcb/README.md) : projet KiCad, Gerber, nomenclature et gabarit. Pas encore fabriquée.
- **Témoins lumineux** (facultatifs) : réception sur GP10, émission sur GP11, serveur prêt sur GP12. Câblage dans [docs/MATERIEL.md](docs/MATERIEL.md#témoins-facultatifs).

## 2.20
- **Page Postes revue** : des vignettes dont la taille s'adapte au nombre de postes (31 tiennent sur un écran d'ordinateur), un panneau pour le poste choisi, un bouton pour lire tous les écrans, et l'activité d'un seul poste à la demande.

## 2.19
- **Poste émulé** : il continue quand tu changes d'onglet, tant qu'une page de NanoTete reste ouverte. Il peut avoir sa propre fenêtre, et plusieurs postes émulés tournent ensemble.
- Page Technique : les échanges des postes émulés figurent dans la vue Trames, avec la mention « émulé ».

## 2.18
- **Poste émulé** : un TO7/70 ou un MO5 tourne dans la page web et se sert du serveur comme un vrai poste (menu, BASIC, LOGO, LSE, fichiers, messagerie, jeux à deux). Ses mémoires mortes se copient depuis ta propre machine, par le réseau.

## 2.17
- **Bataille navale** (`NAVALE`) : deux postes l'un contre l'autre, ou un poste contre la machine.
- **Quiz** (`QUIZ`) : seul ou à plusieurs postes, 80 questions fournies dans `QUIZ.DAT`, que tu peux compléter.
- Page Disquettes : **Modifier** ouvre aussi les fichiers de texte.
- Les échanges entre programmes par le tableau commun n'encombrent plus le journal quand leur premier octet vaut 1.

## 2.16
- **Console du serveur conforme à l'original** : comparée écran par écran avec le logiciel 3.3 de 1985 sous émulateur DOS. Mêmes textes, mêmes places, mêmes touches : la barre d'espace passe au choix suivant, Tab abandonne la commande, une saisie refusée reste affichée à côté du champ, l'impression et l'état du spool se présentent comme à l'époque.
- Le changement de disque montre le catalogue de la nouvelle disquette, et l'arrêt indique sur quels lecteurs des fichiers sont encore ouverts.

## 2.15
- **LOGO sur MO5, complet** : `systeme.py` installe aussi `LOGORAM.MO5`, le complément réseau qui lui apporte ses fichiers (SAUVE, RAMENE, CATALOGUE, LECTEUR, SYSTEME). Essayé sur du vrai matériel, prise en main comprise. Une démonstration `DEPART.LOG` est fournie.
- **LSE sur MO5** : il démarre depuis le menu, avec la cartouche de 64 Ko. Programmes, fichiers de données et catalogue essayés sur du vrai matériel. Un écran d'accueil `DEPART.LSP` est fourni, et le mode d'emploi résume les commandes.
- Corrigé : l'année de certains fichiers s'affichait « 126 » dans un catalogue.
- **Page Classe** : tous les écrans côte à côte ; lancer un programme, arrêter, passer au BASIC ou envoyer un message à tous les postes cochés.
- **Historique de la liaison** : taux de répétitions heure par heure, gardé dans le Pico.
- **Sauvegarde automatique** des disquettes sur l'extension, datée, avec restauration. ⚠️ Essayée en simulation seulement.
- Les réglages de la page Paramètres repartent de leurs valeurs d'usine à la mise à jour.

## 2.14.1
- Corrigé : la numérotation des listings d'impression interrogeait une mauvaise adresse mémoire.

## 2.14
- **Liaison plus robuste** : le Pico lisait et posait les données au ras du front d'horloge ; il travaille maintenant au milieu du bit. Les délais ont été recentrés d'après des mesures sur TO7/70 et MO5.
- **Page Paramètres** : réglages de la liaison, recherche automatique de leurs limites, réglages généraux (nom sur le réseau, heure légale, démarrage…), export et import. Ils sont gardés dans le Pico.
- **Interface refaite** : navigation par colonne, ou en bas de l'écran sur un téléphone ; poste choisi une fois pour toutes les pages ; couleurs claires ou sombres ; recherche de fichiers ; raccourcis Ctrl+S et Ctrl+Entrée dans l'éditeur.
- **Stockage en option** : carte SD ou mémoires I2C 24Cxx. ⚠️ Essayé en simulation seulement.

## 2.13
- Onglet Technique refait : qualité de la liaison poste par poste (répétitions et leurs causes, délais, historique), échanges expliqués en clair avec le détail de chaque octet, légende des sigles.
- Analyseur logique dans la page : horloge et données à 5 MHz pendant 26 ms, trames décodées, mesures, déclenchement sur le prochain raté, export `.vcd`.

## 2.12
- TO7/70 et MO5 essayés ensemble sur du vrai matériel, et une rubrique de dépannage pour le câblage à deux postes.
- La page web ne demande plus de clé : toute personne du réseau local peut agir. Seule la mise à jour du firmware en demande encore une, lue par `maj.ps1`.
- Corrigé : la page affichait « Pico injoignable » en permanence (défaut de la 2.11, jamais publiée).

## 2.11
Le MO5, essayé sur du vrai matériel.
- Prise en main à distance du MO5 : écran, clavier, arrêt d'un programme. Couleurs du MO5 dans la page.
- Les programmes de la disquette RESEAU marchent sur TO7/70 et MO5.
- Un poste éteint ou débranché disparaît de la page au bout d'une minute environ (tant qu'elle est ouverte).
- Fichiers binaires « étendus » du MO5 (LOGO dans la cartouche de 64 Ko) ; sans cartouche, ou si elle relit mal, le poste revient au menu.
- `systeme.py` corrige aussi le siècle de `DATE$` dans le BASIC du MO5, et prend `LOGO.MO5`.

## 2.10
Corrections issues d'une campagne de tests sur un vrai TO7/70.
- Réponses plus rapides (code de la ligne en mémoire vive) : quelques appels sur cent étaient ratés.
- Une lecture d'écran à distance pouvait écraser une demande du poste, qui relisait alors l'ancienne réponse.
- Fichiers à accès direct : écrire au-delà de la fin agrandit le fichier au lieu de donner l'erreur 150.
- Messages de plus de 47 caractères envoyés à l'écran d'un poste.
- Page web : plus de réponses coupées quand plusieurs navigateurs l'utilisent en même temps, et un rappel quand un programme est lancé depuis un autre lecteur que B:.

## 2.9
Première version publiée. Les fichiers système d'époque ne sont plus dans le firmware : ils se lisent sur la disquette du lecteur A. `systeme.py` les met en place, et la page prévient s'ils manquent.

## 2.8
Retour automatique à l'ancienne version après une mise à jour ratée. Relais PC : IA, météo, actualités, agenda, PDF et papier.

## 2.7
Disquettes : 2,7 Mo au lieu de 1,9. Fichiers de plus de 64 Ko. Des disquettes illisibles ne sont plus reformatées sans demander ; un disque plein ne fait plus perdre le fichier remplacé.

## 2.6
Écran « Serveur » : console et invite de commandes.

## 2.5
Prise en main à distance du TO7/70.

## 2.4 et avant
Démarrage du TO7/70 par le réseau, disquettes, impressions, messagerie, page web, éditeur BASIC, sauvegarde.
