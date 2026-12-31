# TO7/70 virtuel

Pour essayer NanoTete sans matériel, sous Linux (ou WSL) : le vrai code du serveur (`server.h`, `services.h`, `central.h`, `fic.h`) relié à l'émulateur [Theodore](https://github.com/Zlika/theodore). La liaison série n'est pas simulée : les échanges passent directement de l'un à l'autre.

```sh
python3 ../systeme.py nr33to7.zip basicrom.zip nr33.zip   # fichiers d'époque, voir docs/INSTALLATION.md
sh prepare.sh                                             # télécharge et compile
python3 essai_relais.py                                   # essai complet, écrans dans ecrans.png
```

`emu` se pilote par ses arguments, exécutés dans l'ordre :

| Argument | Effet |
|---|---|
| `i DISQUE fichier` | met un fichier sur une disquette |
| `m n DISQUE` | place la disquette dans le lecteur n (1 : A) |
| `r s` | laisse tourner s secondes |
| `k texte`, `K code` | tape du texte (`\|` : Entrée), appuie sur une touche |
| `E fichier` | copie d'écran : forme puis couleur, 8000 octets chacune |
| `P DISQUE prog`, `M texte` | envoie un programme, un message |
| `S port durée` | ouvre la page web sur ce port ; clé `secret12` |

Démarrer jusqu'au menu : `m 1 SYSTEME m 2 RESEAU r 1.5 K 47 r 1 k A r 7`

Theodore est sous licence GPL 3 ; `theodore.patch` en est une modification et suit donc cette licence, tout comme le programme `emu` une fois compilé.
