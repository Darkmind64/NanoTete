# Installation

Les scripts sont prévus pour Windows 10 ou 11, avec le PowerShell d'origine. Le [câblage](MATERIEL.md) peut être fait avant ou après.

## 1. Récupérer NanoTete

Télécharge `NanoTete-x.y.zip` dans les [versions publiées](../../../releases) et décompresse-le, par exemple dans `C:\NanoTete`. Tu obtiens un dossier `nanotete`. Les fichiers personnels (clé, adresse, sauvegardes) seront créés **à côté** de ce dossier, jamais dedans : tu peux donc le remplacer sans rien perdre.

Les scripts téléchargés sont parfois bloqués par Windows. Une fois pour toutes, dans PowerShell :

```powershell
cd C:\NanoTete\nanotete
Get-ChildItem -Recurse | Unblock-File
Set-ExecutionPolicy -Scope Process Bypass    # pour cette fenêtre seulement
```

## 2. Mettre le firmware dans le Pico

1. Maintiens le bouton **BOOTSEL** du Pico enfoncé en le branchant en USB.
2. Un lecteur `RP2350` apparaît : copie dessus `nanotete_sniffer.uf2`.
3. Le Pico redémarre tout seul.

## 3. Le relier au WiFi

Pico toujours en USB :

```powershell
.\wifi.ps1
```

Le script liste les réseaux **2,4 GHz**, demande le nom et le mot de passe, puis affiche l'adresse du Pico. Le mot de passe va directement dans le Pico : il n'est écrit nulle part sur le PC. Le script crée aussi `cle.txt`, la **clé** qui autorise les modifications.

Tu peux ensuite alimenter le Pico où tu veux, avec n'importe quel chargeur USB.

## 4. Ouvrir la page

Va sur <http://nanotete.local/> (ou l'adresse affichée). À la première action, la page demande la clé : lance `copie-cle.cmd`, puis colle.

## 5. Installer les fichiers système

Les menus et le BASIC réseau d'époque **ne sont pas fournis**. Télécharge ces trois archives sur la page [Logiciels officiels de nanoreseau.net](https://www.nanoreseau.net/doku.php?id=logiciels_officiels_nr) :

| Archive | Apporte |
|---|---|
| `nr33to7.zip` | menu, BASIC et NRDOS du TO7 et du TO7/70 |
| `basicrom.zip` | le BASIC du TO7 de novembre 1986 : celui de 1985 plante sur `EOF` |
| `nr33.zip` | les fichiers du MO5, et la table qui reconnaît les machines |

Avec [Python 3](https://www.python.org/downloads/) installé :

```powershell
python systeme.py nr33to7.zip basicrom.zip nr33.zip
.\installe-disques.ps1
```

`systeme.py` crée la disquette `disques\SYSTEME`, et corrige au passage le siècle dans la date du BASIC (19xx devient 20xx). `installe-disques.ps1` envoie au Pico `SYSTEME` et `RESEAU`, la disquette de programmes fournie.

Dans l'onglet **Disques**, vérifie que `SYSTEME` est dans le lecteur **A** et `RESEAU` dans le lecteur **B**.

## 6. Démarrer le TO7/70

1. Cartouche **BASIC 1.0** en place, boîtier nanoréseau branché, allume le TO7/70.
2. Au menu de départ, choisis le BASIC : le boîtier appelle le serveur, et le **menu du nanoréseau** s'affiche.
3. Choisis **BASIC**. Il se charge, puis lance `DEPART.BAS` du lecteur B : c'est le menu des programmes.

Dans l'onglet **Postes**, tu vois le poste s'annoncer et ses fichiers passer. Rien ? Direction le [dépannage](DEPANNAGE.md).

## 7. Facultatif

- **Sauvegarde automatique** : planifie `sauvegarde.ps1` dans le Planificateur de tâches de Windows. Les 30 dernières sauvegardes différentes sont gardées dans `sauvegardes`.
- **Relais PC** (IA, météo, PDF…) : voir [Utilisation](UTILISATION.md#le-relais-sur-le-pc).

## Mettre à jour

Remplace le dossier `nanotete` par la nouvelle version, puis :

```powershell
.\sauvegarde.ps1
.\maj.ps1
```

Le nouveau firmware est d'abord mis **à l'essai**. S'il ne fonctionne pas, l'ancien revient tout seul en une à quelques minutes, et la page te le signale.
