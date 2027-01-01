# Composants d'autres auteurs

## Dans ce dépôt
- **Empreintes KiCad** (`pcb/`) : résistances, condensateurs, LED, supports, bornier et trous de fixation viennent des bibliothèques KiCad, CC BY-SA 4.0 avec l'exception KiCad qui laisse le circuit sous la licence de son auteur.
- **littlefs** (`lfs/`) : © The littlefs authors, © Arm Limited, licence BSD 3 clauses, voir `lfs/LICENSE.md`.

## Dans le firmware compilé (versions publiées)
- **Raspberry Pi Pico SDK** : © Raspberry Pi (Trading) Ltd, BSD 3 clauses.
- **cyw43-driver** et le microprogramme de la puce WiFi Infineon : © George Robotics, © Infineon ; [licence propre aux cartes Raspberry Pi](https://github.com/georgerobotics/cyw43-driver/blob/main/LICENSE.RP). Le firmware ne doit donc servir que sur un Pico 2 W.
- **lwIP** : © Swedish Institute of Computer Science, BSD 3 clauses.
- **TinyUSB** : © Ha Thach, MIT.
- **newlib** : [licences diverses](https://sourceware.org/newlib/COPYING.NEWLIB).

## Non fournis
- Menus, BASIC, NRDOS et table des signatures du nanoréseau (Léanord, université de Lille, Microsoft) : à récupérer par l'utilisateur.
- ROM des machines Thomson, nécessaires seulement au TO7/70 virtuel.

## À propos de la compatibilité
Le protocole a été reconstitué à partir de documents publics et de l'observation du logiciel d'origine. Deux très courtes séquences de code 6809 (déplacement de la pile avant un chargement imposé, code de l'application), nécessaires pour dialoguer avec les machines, suivent celles du serveur d'époque. [picoreseau](https://github.com/BwanaFr/picoreseau) a servi d'inspiration ; aucun code n'en est repris.
