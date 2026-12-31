# Moniteur SQMON

Quatre versions sont citées : SQUALEMON 1.2 (1.2a et 1.2b, 4 Ko), SQMON V2R0, V2R1 (8 Ko, celle de Phosquale) et une 2R7 à reconstituer (p=107500).
Auteur des V2 : Didier Cugy. Référence complète : sa [documentation technique](https://www.vieuxordis.com/musee/squale/Documentation_technique_du_Squale.html), dont ce
qui suit est un abrégé.

## Commandes

`Cxxxx` charge une cassette, `E` charge et lance, `Sxxxxyyyyzzzz` enregistre, `Gxxxx` lance, `Mxxxx` montre et modifie la mémoire, `D` démarre sur la
disquette, `R` réinitialise. `C` s'emploie sans adresse ✔.

## Démarrage ✔

1. Initialisation des PIA, de l'ACIA, de l'EF9365.
2. Essai de démarrage : unité « cartouche », puis disquettes. Le secteur 1 de la piste 0 est chargé en C100 et exécuté, sans contrôle de son contenu.
3. Sans succès, invite `*`.

Présence de la carte contrôleur : F08A est écrit puis relu.

## Points d'entrée

| Adresse | Rôle |
|---|---|
| F100 | entrée à chaud |
| F103 | initialise les entrées et sorties |
| F106, F109 | lit un caractère, sans puis avec écho |
| F10C | teste le clavier |
| F10F | affiche un caractère |
| F113 | lit un secteur de disquette |

Vecteurs en RAM : EFF4 SWI3, EFF6 SWI2, EFF8 FIRQ, EFFA IRQ, EFFC SWI, EFFE NMI.

## Fonctions SWI (`SWI` suivi du numéro)

| N° | Rôle |
|---|---|
| 00, 01, 02, 03, 04 | lire A, afficher A, imprimer A, tester le clavier, tester l'imprimante |
| 09 | retour au moniteur |
| 10 à 13 | disque : configurer une unité, interroger ou changer la densité, choisir l'unité A, revenir en piste 0 |
| 14 à 18 | disque, piste A et secteur B : lire vers X, écrire depuis X, vérifier, formater la piste avec les données en X, se placer |
| 20 à 25 | modes graphique et texte, effacement, couleur A, type de trait A |
| 29 à 2F | fenêtre, point, segment, segment depuis le point courant, déplacement, position, couleur d'un point |
| 30 | crayon (2R1 ; vide en 1.2B) ✔ : A = 0 attend un point, 1 lit, 2 lit avec éclair ; rend X et Y en mots dans le bloc pointé par X, -1 si rien |
| 31 à 36 | remplissages, arcs, texte, motif |
| 38 | manettes et convertisseur analogique : voie A |
| 39, 3A, 3B | musique, date, cassette |
| 40 à 43 | message en X terminé par 04, saut de ligne, A en hexadécimal, caractère ajouté à l'entrée |
| 44 à 48 | port série : recevoir, émettre, tester, régler, prêt à émettre |

Coordonnées et paramètres graphiques : mots de 16 bits dans un bloc pointé par X.

Disque ✔ : Z = 1 si l'opération réussit. Quatre unités logiques, décrites par cinq octets chacune ; 10 secteurs par face en simple densité, 16 en double ; au-delà,
la face 1. Après un démarrage manqué ou sur disquette, les unités 0 et 1 sont les deux premiers lecteurs et l'unité 2 la cartouche ; après un démarrage sur cartouche, l'unité 0 est la cartouche, 1 et 2 les lecteurs.
La cartouche se lit par blocs de 256 octets : en piste 0, bloc = secteur / 2 ; ensuite, bloc = 10 x piste + secteur - 8. ✔ mesuré. La sélection renvoie C = 1 si la carte est absente.

## Où la documentation et le 2R1 diffèrent

La documentation technique décrit la V2R0. Le 2R1, observé dans Phosquale pour écrire `rom/SPEC.md`, fait autrement :

| Sujet | Documentation | 2R1 observé |
|---|---|---|
| `$30` | non implantée | crayon optique |
| `$36`, motif | après la lettre : delta X, puis delta Y | delta Y, puis delta X |
| `$38`, boutons | 0 au repos, 128 enfoncé | 128 au repos, 0 enfoncé |
| `$39`, durées N0 à N9 | dix durées, de la double croche à la ronde pointée | deux seulement : longue (N2, N4, N6, N8) et courte (N3, N5, N7, N9) ; N0 et N1 inutilisables |
| cassette, octet qui suit les données | 0 : un autre enregistrement suit | 0 : fin ; toute autre valeur : un autre suit |

On ne sait pas si la V2R0 se comportait comme sa documentation : elle n'a pas été essayée.

## Effacer sur la dernière ligne ✔

Avec le 2R1, les codes `0E`, `18`, `10` et `0F` envoyés sur la dernière ligne de la fenêtre font défiler l'écran, sauf en mode page : le moniteur efface en écrivant des espaces, et le dernier tombe dans la dernière case.
Pour effacer sans défiler : `17 0E 16`, mode page, effacer, mode rouleau. `0F` y vide en plus presque tout l'écran à l'image ; `17 0F 16` aussi. SQLMON fait de même depuis la version 2026.9 ; avant, il ne défilait pas. Mesuré en envoyant les mêmes octets à F10F.

## Modem par le moniteur 2R1 ✔

| Appel | Effet |
|---|---|
| `SWI 47`, A = `$22` | ACIA en 7 bits, parité paire, 1 bit d'arrêt |
| `SWI 47`, A = `$42` | prend la ligne, bit 4 de REG1 à 0 : émission à 75 bauds, celle d'un terminal |
| `SWI 47`, A = `$43` | prend la ligne, bit 4 à 1 : émission à 1 200 bauds |
| `SWI 47`, A = `$40` ou `$41` | raccroche |
| `SWI 44`, `45`, `46`, `48` | attendre un octet, en envoyer un, octet présent ?, émission libre ? (les deux derniers : BNE si oui) |

L'effacement et le défilement du moniteur durent plus qu'un caractère à 1 200 bauds : un programme doit vider l'ACIA pendant ce temps.

## Touches ✔

Mesuré dans Phosquale en tenant une touche. La fiche commerciale annonce un bip à chaque frappe : ni le 1.2B ni le 2R1 n'écrivent dans le générateur de son à ce moment.
Répétition : 1.2B, après 13 images, puis toutes les 4 (12 par seconde) ; 2R1, toutes les 22 ou 23 images (un peu plus de 2 par seconde).
