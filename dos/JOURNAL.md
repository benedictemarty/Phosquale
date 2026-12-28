# SQDOS : journal de l'étape 1 (lire)

Dans Phosquale : `essai_dos.c` est `tests/test_sqdos.c`, `asmram.c` et `disque.c` sont dans `tools/`, la disquette est `build/dos/systeme.imd`.

Auteur : bmarty. Licence : EUPL 1.2. Écrit à partir de SPEC.md, MONITEUR.md et MATERIEL.md seulement, sans source ni désassemblage de FLEX.

## Construire et essayer

`make` construit `systeme.imd` ; `make essai` lance les essais ; `make contre` introduit 36 défauts, un par un, et vérifie que chacun est vu. Le titre n'est écrit que dans `titre.inc`.

| Fichier | Contenu |
|---|---|
| dos.asm | assemble le système : equ, variables, noyau, fms, disques, froid, titre et date (.inc) |
| amorce.asm | secteur d'amorçage, un seul secteur |
| cat, list, jump, date, asn, version (.asm) | commandes |
| asmram.c | assemble pour la RAM, voir « Assembleur » |
| disque.c | disquettes : création, fichiers, amorçage, contrôle, défauts volontaires |
| essai_dos.c, contre.sh | essais et contre-épreuves |
| erreurs.txt, lisezmoi.txt | textes de ERRORS.SYS et LISEZMOI.TXT |

## Place

| Zone | Adresses | Pris | Libre |
|---|---|---|---|
| Démarrage à froid | C200-C6FF | 419 | 861 |
| Variables privées et tables | CC50-CCBF | 70 | 42 |
| DOS | CD00-D3FF | 1682 | 110 |
| Gestion des fichiers | D400-DDFF | 1104 | 1456 |
| Accès aux disques | DE00-DFFF | 211 | 301 |
| Amorce | C100-C1FF | 191 | 65 |
| Commandes, C100-C6FF (1536) | CAT 723, LIST 284, JUMP 59, DATE 430, ASN 257, VERSION 174 | | |

- C980-CABF : FCB du système pour ERRORS.SYS et STARTUP.TXT. CAC0-CBFF, 320 octets, reste libre pour le tampon du SIR à l'étape 2.
- $E000-$E5FF n'est pas utilisé.
- Le démarrage à froid loge dans la zone des commandes, qui le recouvre ensuite. Il change alors CD00 en départ à chaud : un programme qui saute en CD00 plus tard retrouve l'invite, sans titre ni date.
- L'écriture (étape 2) a sa place dans D400-DDFF et DE00-DFFF. Le DOS n'a plus que 110 octets, dont 109 d'un seul tenant avant D3E5 : c'est la zone à surveiller.

## Points de la spécification manquants ou contradictoires, et choix

1. **Lecteur vide.** Le moniteur rend le même état ($10) pour un lecteur vide et pour un secteur introuvable. Après un échec, DE00 lit le SIR pour les départager. Vide : B = $10 et C = 1 (C = 0 pour les autres erreurs) ; FMS en fait l'erreur 16. Coût : deux attentes de 2,7 s du moniteur ; les essais contrôlent moins de 10 s.
2. **DE09, disquette protégée ($0B).** SWI 13 rend Z = 1 et B = 0 même si la disquette est protégée, et rien d'autre ne le dit sans écrire. La réponse $0B est programmée mais ne peut pas arriver avec ce moniteur. À revoir à l'étape 2.
3. **Boucles.** La spécification demande de compter les secteurs. Pour un fichier, le contrôle du numéro d'enregistrement suffit : erreur 25 dès le premier secteur revu. Pour le répertoire, dont les numéros sont nuls, on compare à un repère déplacé aux rangs 1, 2, 4, 8... ; compter jusqu'à la capacité prendrait des minutes. Erreur 25 aussi.
4. **Densité.** Elle est déduite du SIR à chaque ouverture (10 secteurs par face : simple ; plus : double), ce qui évite une attente de 4,5 s. L'essai de l'autre densité demandé reste en place dans DE00.
5. **Protection contre la lecture** (octet 15, bit 5) : aucune erreur n'est prévue pour elle. Elle n'est pas appliquée.
6. **Erreur 19**, rang trop grand : l'octet 35 ne peut pas dépasser le tampon ; elle n'est jamais rendue.
7. **Fonctions de l'étape 2** (2, 3, 8, 10, 12, 13, 18, octet écrit) : erreur 1. DE03 et DE06 : Z = 0 et B = $40, « protégée ». Aucune ne touche à la disquette. Un FCB de sortie (CC24) mène donc à l'erreur 1 et à l'invite.
8. **Fonction 9** : place remise à 4. **Fonction 22** : valable aussi pour un fichier séquentiel, relu depuis le début ; avant le premier enregistrement, erreur 24. **Fonction 21** sur un fichier séquentiel : erreur 18. **Fonction 4** sur un FCB qui n'est pas ouvert : erreur 13.
9. **FCB, octets 36-46** : contiennent le repère contre les boucles, pas le nom.
10. **Décalage CC1B** : ajouté aux adresses de chargement, pas à l'adresse de lancement. Remis à zéro avant chaque commande.
11. **Dates** : le démarrage demande JJ/MM/AA, la commande DATE prend mois,jour,année, comme écrit. DATE répond avec le mois en lettres pour lever le doute.
12. **Fin d'un champ** : GETFIL n'accepte après un nom que l'espace, la virgule, la fin de ligne ou le séparateur ; GETHEX et INDEC s'arrêtent à tout caractère non alphanumérique (LIST en a besoin pour « 10-20 »). Les espaces et une virgule qui suivent sont passés.
13. **INCH** : l'écho saute les caractères de commande, sauf $08 et $0D, sinon ils agiraient sur l'écran.
14. **Erreur** : le reste de la ligne est abandonné. « NO LINK » rend 26 à l'appelant de DOCMND, « WHAT? » 21, « NOT THERE » 4.
15. **ERRORS.SYS et STARTUP.TXT** sont cherchés sur le lecteur des commandes. Si c'est lui qui est vide, le message est « DISK ERROR #16 » : relire un lecteur vide dépasserait dix secondes.
16. **LIST fichier,10** montre de la ligne 10 à la fin. **CAT** cache les fichiers protégés contre le catalogue.
17. **Fichier d'entrée** (CC26) : à sa fin, GETCHR rend un retour puis revient au clavier.
18. **DOCMND** : la commande appelée finit par WARMS, qui ferme tous les fichiers, donc aussi ceux de l'appelant. C'est ce que dit la spécification. DOCMND peut être imbriqué.

19. **Touche d'effacement** : $7F est rendu $08 en un seul endroit, la lecture de touche sans écho (D3E5), dont INCH, INCH2, GETCHR, D3FB et la question de la date se servent. En début de ligne, INBUFF renvoie le curseur à sa place par $09. Un $7F lu dans un fichier d'entrée reste $7F pour GETCHR ; INBUFF l'ignore, comme les autres caractères de commande.
20. **CC00 à $7F** : si un programme choisit $7F comme caractère d'effacement, INBUFF n'efface plus, puisque les entrées ne rendent jamais $7F. La spécification n'en parle pas ; non traité.
21. **Mots de la console**, D3E5 à D3FB : D3F3 contient $F100, l'entrée à chaud du moniteur. D3E7 mène à un RTI ; D3E9 à D3F1 et D3F5, à un RTS.

## Défauts constatés dans les fichiers fournis

- **asm6809** n'écrit que des images de ROM, de $F000 à $FFFF, et sa liste coupe les données à cinq octets. Il n'a pas été modifié : `asmram.c` inclut son source tel quel et range le code ailleurs.
- **moniteur.bin** n'a pas le mode 64 colonnes de MONITEUR.md, 6.1 : $1F $36 affiche « 6 », et la commande W n'a pas d'effet visible.
- **SWI 12** répond « bon » pour l'unité 2 sans cartouche ; ses secteurs sont alors pleins de $FF. SQDOS en fait l'erreur 16.

## Limites

- Le moniteur ne voit une touche que si on l'interroge. PUTCHR le fait tous les quatre caractères, mais un appui bref pendant une lecture de disquette, une relance du moteur ou un défilement est perdu ; il faut insister. De même, ce qui est tapé pendant un chargement se perd.
- Une adresse hors de la disquette coûte environ 20 s avant l'erreur 9 : deux essais complets du moniteur.
- Un accès direct relit la carte à chaque fois : deux ou trois lectures par enregistrement.
- Cartouches (unité 2) : seul le cas de la cartouche absente est essayé.

## Vérifié, et non vérifié

Vérifié sur l'émulateur, avec des disquettes faites par `disque.c` : tous les groupes de `essai_dos.c`. La plupart des contrôles comptés sont les registres gardés, revus à chaque appel ; le nombre total ne mesure donc pas la couverture. La touche d'effacement et la flèche gauche sont essayées par la matrice du clavier, à l'invite et à la date, en comparant l'écran point par point avant et après. Vu aussi à l'écran, avec le programme `phosquale`, en 40 colonnes.

Non vérifié : une vraie machine ; une vraie disquette FLEX ; un vrai programme FLEX ; l'affichage en 64 colonnes (seule la longueur des lignes de CAT, 39 au plus, est contrôlée) ; DE09 sur une disquette protégée ; l'usage réel des adresses DDFD et D82B.
