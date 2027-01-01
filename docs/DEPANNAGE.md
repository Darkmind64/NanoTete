# Dépannage

Commence par l'onglet **Postes** (qui parle ?) puis **Technique** : la vue *Liaison* dit quel poste a des ratés et de quel genre, *Trames* montre les échanges en clair, *Analyseur logique* le signal lui-même (choisis « Au prochain raté » pour figer la capture dessus).

## Le Pico

| Symptôme | À essayer |
|---|---|
| `nanotete.local` ne répond pas | Utilise l'adresse IP (dans `ip.txt`). Certains réseaux et téléphones bloquent les noms en `.local`. |
| Pas de WiFi | Le Pico ne connaît que le **2,4 GHz**. Relance `wifi.ps1` en USB. Voyant fixe : connecté ; clignotant : il cherche. |
| « Il manque les fichiers système » | Étape 5 de l'[installation](INSTALLATION.md#5-installer-les-fichiers-système). |
| « Les disquettes sont illisibles » | Rien n'a été effacé. Débranche et rebranche. Si le message revient : reformate depuis la page, puis restaure une sauvegarde. |
| « L'ancienne version a été remise » | La mise à jour n'a pas démarré correctement. L'ancienne fonctionne : tu peux réessayer. |
| Plus rien du tout | BOOTSEL enfoncé en branchant l'USB, puis recopie `nanotete_sniffer.uf2`. Les disquettes et le WiFi sont conservés. |

## Le TO7/70 ne trouve pas le réseau

1. **Aucune activité** dans la page quand tu allumes le poste : le signal n'arrive pas. Vérifie les paires données et horloge, la masse, et les interrupteurs du boîtier.
2. **« données inversées »** dans le journal : A et B sont échangés sur une paire.
3. **Le poste appelle mais rien ne suit** : l'émission du Pico ne passe pas. Mesure DE au repos (moins de 0,8 V), et vérifie que RE est bien à la masse.
4. **Beaucoup de reprises** : bouchon absent ou mal placé, paires non torsadées, masse manquante.
5. Le bouton **Tester les modules** (onglet Technique) envoie une trame et vérifie que le Pico se relit. À faire sans qu'un poste soit en train de charger.
6. Pour l'horloge, le journal sait dire si elle est vue. En dernier recours, change **Front d'horloge** dans Paramètres, Liaison.

`moniteur.ps1`, Pico en USB, montre les mêmes trames et les enregistre dans un fichier `capture_….txt`.

## Deux postes ensemble

Chaque poste marche seul, mais à deux les chargements échouent par moments (beaucoup de reprises, « pas d'écho », copies d'écran ratées) : c'est le câblage qu'il faut regarder en premier.

- **Change l'ordre des postes sur le câble**, en laissant le bouchon dans la dernière prise. Chez moi, dans l'ordre Pico, TO7/70, MO5, environ une copie d'écran sur trois échouait. Les deux postes intervertis, plus aucune sur plus de 1 400. Je ne sais pas si c'est l'ordre lui-même ou un contact refait en rebranchant.
- Tout éteint, vérifie la ligne au multimètre : environ 55 Ω entre 1 et 4, et entre 3 et 5.
- Essaie aussi chaque boîtier seul, à chaque place.

## Le menu s'affiche, mais…

| Symptôme | Cause probable |
|---|---|
| Le BASIC se charge puis plante sur `EOF` | C'est le BASIC de 1985 : refais `systeme.py` avec `basicrom.zip`. |
| La date est en 19xx | BASIC installé sans passer par `systeme.py`. |
| Pas de menu des programmes | Le lecteur B ne contient pas `DEPART.BAS` : mets-y la disquette `RESEAU`. |
| `Out of Memory` | Programme prévu pour une autre machine ou trop gros sous le BASIC réseau. |
| LOGO ou LSE refusent de démarrer | Normal sur un TO7/70 : pas assez de mémoire. Sur MO5, LOGO demande la cartouche de 64 Ko ; le journal dit « pas de cartouche de 64 Ko » si elle ne répond pas ou relit mal : contacts à nettoyer, sinon une puce de RAM. |
| `Error 7 in 10` au lancement du menu sur MO5 | `DEPART.BAS` d'avant la 2.11 : remplace-le, sur chaque disquette. |
| Dessins brouillés sur MO5 | Programme écrit pour le TO7. |

## Le relais

| Symptôme | À essayer |
|---|---|
| « Pas de réponse : le PC est-il allumé ? » | `installe-relais.ps1`, puis regarde `relais.log`. |
| « Ollama ne répond pas » | Lance Ollama. |
| « Le modèle … n'est pas installé » | `ollama pull` avec ce nom, ou change `modele` dans `relais.json`. |
| Rien ne sort sur papier | Imprimante réseau n° 1 à 3 choisie ? Imprimante par défaut de Windows prête ? |

## Demander de l'aide

Ouvre une [issue](../../../issues) avec la machine, le modèle du boîtier, une photo du câblage et un extrait du journal. **Ne publie jamais** `cle.txt` ni `relais.json`. Et rappelle-toi l'[avertissement](../README.md#à-lire-avant-tout) : je ferai au mieux, avec l'aide de l'IA.
