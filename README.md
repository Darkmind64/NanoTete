# NanoTete

**Un serveur de nanoréseau Thomson dans un Raspberry Pi Pico 2 W.** Il remplace le PC « tête de réseau » des salles de classe des années 1980 : branche un TO7/70 équipé de son boîtier nanoréseau, il démarre, charge son BASIC et ses programmes par le réseau, comme en 1985. Le tout se gère depuis une page web.

> [!WARNING]
> ## À lire avant tout
> **Je ne suis pas programmeur.** Je suis dépanneur informatique, passionné d'électronique et de vieilles machines. **Tout ce projet a été développé en *vibe coding*** : j'ai donné les idées, monté le matériel et fait les essais, et une IA (Claude, d'Anthropic) a écrit le code, les tests et cette documentation.
>
> Concrètement :
> - Je ne peux pas garantir la qualité du code, ni répondre à toutes les questions techniques à son sujet.
> - Il fonctionne **chez moi**, avec **un TO7/70 et un MO5**, ensemble ou séparément. Je n'ai **jamais essayé plus de deux postes**.
> - La page web n'est **pas faite pour être exposée sur Internet** : pas de HTTPS, et la lecture des fichiers est libre pour toute personne de ton réseau local.
> - Tu branches un montage maison sur une machine de collection. **Vérifie ton câblage**, garde des sauvegardes, et fais-le à tes risques : aucune garantie, aucune responsabilité.
>
> Les corrections, relectures et conseils de vrais programmeurs sont les bienvenus !

![Le TO7/70 vu dans la page web](docs/images/web_main.png)

## Ce que ça fait

- **Démarrage des postes par le réseau** : menu, BASIC réseau, NRDOS.
- **Disquettes** : jusqu'à 10 lecteurs (A: à J:), 2,7 Mo dans le Pico. Programmes, fichiers de données, fichiers indexés, droits, verrouillages.
- **Imprimante réseau** : les listings arrivent sur la page, et en PDF ou sur papier avec le relais.
- **Messagerie** entre les postes et le serveur, heure et date du réseau.
- **Page web** : postes en direct, gestion des disquettes, éditeur BASIC, envoi de programmes, sauvegarde et restauration.
- **Prise en main à distance** : l'écran et le clavier du TO7/70 dans le navigateur.
- **Poste émulé** : un TO7/70 ou un MO5 dans le navigateur, pour essayer un programme à plusieurs avec une seule vraie machine.
- **Écran « Serveur »** : une console 80 × 25 qui reprend les écrans et les touches du logiciel serveur 3.3, et une invite façon DOS.
- **Outils de mesure** : qualité de la liaison poste par poste, trames expliquées en clair, analyseur logique, recherche automatique des limites de chaque réglage.
- **Mode classe** : tous les écrans côte à côte, un programme ou un message pour tous.
- **Stockage en option** : carte SD ou mémoires I2C, avec sauvegarde automatique datée.
- **Mises à jour par le WiFi**, avec retour automatique à l'ancienne version si la nouvelle ne démarre pas.
- **Relais PC (facultatif)** : pose des questions à une IA locale depuis le TO7, météo, actualités, agenda, impressions.

| | |
|---|---|
| ![Menu](docs/images/to7_menu.png) | ![IA](docs/images/to7_ia.png) |
| Le menu de la disquette fournie | Une réponse de l'IA, sur un vrai TO7/70 |
| ![Infos](docs/images/to7_infos.png) | ![Serpent](docs/images/to7_serpent.png) |
| La météo (données d'exemple) | Un jeu avec scores partagés |

## Ce qui a été vérifié

| Élément | État |
|---|---|
| TO7/70 + BASIC réseau | ✅ utilisé sur du vrai matériel |
| Page web, disquettes, prise en main, mises à jour | ✅ sur le vrai Pico |
| Retour automatique après une mise à jour ratée | ✅ sur le vrai Pico, avec un firmware cassé exprès |
| Relais : IA, actualités, PDF | ✅ sur Windows 10 |
| Relais : choix de la ville, envoi à l'imprimante | ✅ sur Windows 10 |
| Relais : agenda | ⚠️ testé seulement en simulation |
| Arrêt du serveur ou redémarrage du Pico pendant qu'un poste travaille | ✅ sur du vrai matériel |
| Gros volumes, disque plein, coupures de courant | ⚠️ testé en simulation |
| Carte SD, mémoires I2C | ⚠️ testé seulement en simulation |
| MO5 + BASIC réseau, NRDOS, prise en main | ✅ sur du vrai matériel |
| MO5 : LOGO dans la cartouche de 64 Ko, avec ses fichiers et la prise en main | ✅ sur du vrai matériel |
| MO5 : LSE dans la cartouche de 64 Ko | ✅ programmes et fichiers essayés sur du vrai matériel |
| Bataille navale et quiz à plusieurs | ✅ TO7/70 contre MO5 ; quiz jamais essayé à plus de deux |
| Carte imprimée | ⚠️ contrôlée par KiCad, jamais fabriquée |
| Témoins lumineux | ⚠️ sorties vérifiées sur le vrai Pico, LED pas encore montées |
| Poste émulé (TO7/70, MO5) | ✅ avec le vrai Pico ; MO5 émulé contre un vrai TO7/70 à la bataille navale ; LOGO et LSE essayés seulement avec le serveur sur PC |
| Page Classe, historique de la liaison | ✅ avec deux postes |
| Sauvegarde automatique sur carte SD | ⚠️ testé seulement en simulation |
| MO5 : `NODE:` ou `CLONE` vers un poste éteint | ❌ fige le MO5 au bout de 18 s (le TO7/70 rend l'erreur 53) |
| TO7/70 et MO5 en même temps | ✅ sur du vrai matériel, mais [sensible au câblage](docs/DEPANNAGE.md#deux-postes-ensemble) |
| Plus de deux postes | ❌ prévu, jamais essayé |
| LOGO et LSE réseau | ❌ ne tiennent pas en mémoire sur le TO7/70 |

## Il te faut

- un **Raspberry Pi Pico 2 W** (le Pico 1 et le Pico 2 sans WiFi ne conviennent pas) ;
- **deux modules MAX485** et quelques résistances, moins de 20 € en tout ;
- un **TO7/70 avec son boîtier nanoréseau** et une cartouche BASIC 1.0 ;
- un PC Windows pour l'installation (les scripts sont en PowerShell) et du WiFi 2,4 GHz ;
- les **fichiers système d'époque**, à télécharger toi-même : ils appartiennent à leurs auteurs et **ne sont pas fournis ici**. Un script les met en place.

## Documentation

1. [**Matériel**](docs/MATERIEL.md) : composants, câblage, interrupteurs du boîtier ; [carte imprimée](pcb/README.md), pour remplacer le montage volant.
2. [**Installation**](docs/INSTALLATION.md) : du Pico vide au premier démarrage.
3. [**Utilisation**](docs/UTILISATION.md) : la page web, les programmes du TO7, la sauvegarde, le relais.
4. [**Dépannage**](docs/DEPANNAGE.md) : quand ça ne marche pas.
5. [**Fonctionnement**](docs/FONCTIONNEMENT.md) : protocole, architecture, mémoire flash, retour automatique.
6. [**Développement**](docs/DEVELOPPEMENT.md) : compiler, tester, [commandes HTTP](docs/API.md).

Historique des versions : [CHANGELOG.md](CHANGELOG.md).

## Licence et remerciements

Le code de ce dépôt est sous [licence MIT](LICENSE). Les composants d'autres auteurs et leurs licences sont listés dans [TIERS.md](TIERS.md).

Rien de tout cela n'existerait sans ceux qui ont conçu le nanoréseau à l'université de Lille, et sans ceux qui en conservent la mémoire : [nanoreseau.net](https://www.nanoreseau.net) (documentation et disquettes), le forum [system-cfg.com](https://forum.system-cfg.com), l'émulateur [Theodore](https://github.com/Zlika/theodore) et le projet [picoreseau](https://github.com/BwanaFr/picoreseau), qui a ouvert la voie sur Raspberry Pi Pico.

Ce projet n'est lié ni à Thomson, ni à Léanord, ni à l'université de Lille, ni à Microsoft. Les noms cités appartiennent à leurs propriétaires.
