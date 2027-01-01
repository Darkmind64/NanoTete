# Développement

> Le code a été écrit par une IA et relu par personne d'autre. Il est très compact, et les noms sont en français. Les relectures sont bienvenues.

## Les fichiers

| Fichier | Rôle |
|---|---|
| `main.c`, `nr.pio`, `hdlc.h` | matériel, réception et émission des trames |
| `server.h` | protocole, démarrage des postes |
| `services.h` | fichiers et impressions pour les postes |
| `fic.h` | disquettes, fichiers, fichiers indexés |
| `central.h` | ce que le serveur fait faire aux postes, ordres de la page |
| `net.c`, `net.h` | WiFi, serveur HTTP, mises à jour |
| `virtuel.h` | les postes émulés : consignes et réponses par HTTP au lieu de la ligne |
| `emul.js` | le poste émulé : 6809, TO7/70, MO5 ; tourne dans un travailleur partagé, servi à part (`/emul.js`) |
| `emulpage.js` | la page du poste émulé |
| `gardien/` | choix du firmware au démarrage |
| `page.html` | la page web, qui contient aussi `basic.js` et `console.js` |
| `files.h`, `systeme.py` | modules système : aucun par défaut |
| `relais.py`, `imprime.ps1` | le relais |
| `programmes/` | listings BASIC de la disquette `RESEAU` |
| `lfs/` | littlefs |

`basic.js` et `console.js` sont recopiés à la main dans `page.html` : modifie les deux. `emulpage.js` est inséré par `genere.py`, qui joint aussi `emul.js`.

## Compiler

Il faut le [pico-sdk](https://github.com/raspberrypi/pico-sdk) 2.2 avec ses sous-modules, `arm-none-eabi-gcc`, CMake, Ninja et Python 3.

```sh
export PICO_SDK_PATH=/chemin/vers/pico-sdk
python3 genere.py                         # page.html -> page.h
cmake -S . -B build -G Ninja && ninja -C build
python3 assemble.py build                 # gardien + firmware -> .bin, .crc, .uf2
```

`cmake -DSANS_PRIVE=ON` ignore `files_prive.h` : à utiliser pour toute version que tu diffuses. **Ne publie jamais** un firmware compilé avec les fichiers d'époque.

## Tester sur PC

```sh
O="-g -w -fsanitize=address,undefined -DLFS_NO_DEBUG -DLFS_NO_ERROR -DLFS_NO_WARN"
gcc $O -o ts test/test_server.c lfs/lfs.c lfs/lfs_util.c -lm && ./ts                         # protocole et fichiers, avec pertes
gcc $O -DLFS_NO_ASSERT -o td test/test_disques.c lfs/lfs.c lfs/lfs_util.c && ./td disques    # disque plein, coupures, agrandissement
gcc $O -o tg test/test_gardien.c && ./tg                                                     # choix du firmware
python3 test/test_relais.py                                                                  # relais
python3 test/test_gardien_binaire.py build                                                   # vrai binaire du gardien (pip install unicorn)
```

`test_basic.js` et `test_tok.js` comparent le convertisseur BASIC à des programmes que tu fournis.

`test/poste_emule.c` fait tourner le vrai serveur sur PC pour essayer `emul.js` avec Node, sans Pico ; le mode d'emploi est en tête du fichier.

## Le TO7/70 virtuel

`essais/` relie le vrai code du serveur à l'émulateur [Theodore](https://github.com/Zlika/theodore), pour essayer sans matériel. Voir [essais/LISEZMOI.md](../essais/LISEZMOI.md).
