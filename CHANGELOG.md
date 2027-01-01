# Versions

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
