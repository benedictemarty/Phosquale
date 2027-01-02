# SQLDOS : journal des étapes 1 (lire), 2 (écrire) et 3 (logiciels d'époque)

Dans Phosquale : `essai_dos.c` est `tests/test_sqldos.c`, `asmram.c` et `disque.c` sont dans `tools/`, la disquette est `build/dos/systeme.imd`. `make essai` y est `make test-sqldos-long`, `make contre` est `make contre-dos`.
Le vrai moniteur 2R1 et FLEX sont essayés par `make test-sqldos-origine` : démarrage des quatre sortes de disquettes, FORMAT, COPY, LINK, échanges de fichiers.

Auteur : bmarty. Licence : EUPL 1.2. Écrit à partir de SPEC.md, MONITEUR.md et MATERIEL.md seulement, sans source ni désassemblage de FLEX.

## Construire et essayer

`make` construit `systeme.imd` ; `make essai` lance les essais ; `make contre` introduit 127 défauts, un par un, et vérifie que chacun est vu (plusieurs minutes). Le titre n'est écrit que dans `titre.inc`.

| Fichier | Contenu |
|---|---|
| dos.asm | assemble le système : equ, variables, noyau, fms, ecriture, disques, fermer, effacer, froid, titre et date (.inc) |
| amorce.asm | secteur d'amorçage, un seul secteur |
| cat, list, jump, date, asn, version (.asm) | commandes de l'étape 1 |
| copy, format, delete, rename, build, append, save, prot, link, verify, ttyset, recup (.asm) | commandes de l'étape 2 |
| commun, nomme, remplace, filtres, voulu (.inc) | parties partagées par les commandes |
| asmram.c | assemble pour la RAM, voir « Assembleur » |
| disque.c | disquettes : création, fichiers, amorçage, contrôle, défauts volontaires |
| essai_dos.c, contre.sh | essais et contre-épreuves |
| erreurs.txt, lisezmoi.txt | textes de ERRORS.SYS et LISEZMOI.TXT |

## Place

| Zone | Adresses | Pris | Libre |
|---|---|---|---|
| Démarrage à froid | C200-C6FF | 420 | 860 |
| Variables privées et tables | CC50-CCBF | 70 | 42, l'adresse de N: |
| DOS | CD00-D3FF | 1748 | 44 |
| Gestion des fichiers | D400-DDFF, sauf les trous laissés à N: | 2428 | 2 |
| Accès aux disques, fin d'un fichier neuf, entrées du répertoire | DE00-DFFF | 487 | 25 |
| Effacer, renommer, prolonger | E280-E5FF | 838 | 58 |
| Amorce | C100-C1FF | 197 | 59 |

- **E000-E5FF est employé.** L'écriture ne tenait pas dans D400-DFFF : il manquait environ 300 octets. E000-E27F porte les marques des secteurs pris (deux fois 320 octets : 2560 secteurs, plus que 80 pistes, 2 faces et 16 secteurs), E280-E5FF le code qui efface, renomme et prolonge, et depuis l'étape 3 des parties de la lecture et de l'ouverture. Un programme qui écrit dans cette zone casse donc aussi la lecture, jusqu'au prochain démarrage. Aucun des logiciels essayés ne l'a fait.
- **Corrigé dans la 0.45.0** : jusque-là, ce code débordait de six octets en E600-E605, zone du moniteur ; le tableau n'en disait rien. L'option `-Z` de `asmram` refuse maintenant tout octet hors des zones.
- **NET.SYS occupe presque tout ce qui reste** : C700-C718, C71C-C74B (demande), C74D-C83F, CBF7-CBFF, CC42-CC4D, CC96-CCBF (hôte), CCF8, D3BA-D3E4, D417-D434, D721-D753, DD88-DDA1, DDE6-DDFC, DFE7-DFFF, E5C6-E5FF. C719, C71B et C74C restent libres : des programmes y touchent. Si une de ces places change, augmenter le numéro en CCFF et dans `net.asm`.
- Depuis la 0.60.1, les trous de D400-DDFF pris par NET.SYS sont hors des zones de SQLDOS.SYS : l'assemblage échoue si la gestion des fichiers y déborde. Elle n'a plus que 2 octets ; la suite devra loger ailleurs.
- C980-CABF : FCB du système. CAC0-CBBF : secteur de passage. CBC0-CBF6 : état de la place libre, noms à renommer. CBF7-CBFF : libre.
- Le démarrage à froid loge dans la zone des commandes, qui le recouvre ensuite. Il change alors CD00 en départ à chaud : un programme qui saute en CD00 plus tard retrouve l'invite, sans titre ni date.
- Commandes, C100-C6FF, 1536 octets, réservations comprises : FORMAT en prend 1523 (13 libres) et COPY 1439 (97 libres) ; CAT en a 714 de libres, les autres plus de 800. Dans COPY, le tampon du second FCB recouvre la lecture de la ligne, qui ne sert qu'une fois. L'assemblage échoue si une commande dépasse C6FF.

## Étape 2 : comment SQLDOS écrit

- **Ouvrir** (2) prend tout de suite l'entrée du répertoire, avec une taille nulle ; elle disparaît à la fermeture si rien n'a été écrit. Une coupure laisse donc au pire un fichier vide, et la fermeture ne peut pas manquer de place au répertoire.
- **La place libre** est tenue en mémoire tant qu'un fichier est ouvert en écriture sur le lecteur. Chaque secteur est lu avant d'être pris, son lien et son adresse contrôlés. Sur la disquette, la chaîne libre reste entière jusqu'à la fermeture.
- **Fermer** : carte d'un fichier direct, SIR, dernier secteur, lien d'un fichier prolongé, entrée.
- **Prolonger** : l'ancien dernier secteur est récrit sans suite, et n'est relié aux nouveaux qu'à la fermeture. Une coupure laisse l'ancien contenu lisible. Si elle tombe entre ce lien et l'entrée, le répertoire annonce encore l'ancienne longueur ; si elle tombe pendant l'agrandissement d'un fichier direct, sa carte est en avance sur la chaîne. RECUP dit alors « FICHIER ABIME » et ne répare pas : copier le fichier.
- **Effacer** : entrée, lien de la dernière place libre, SIR.
- **Répertoire agrandi** : SIR, secteur mis à zéro, lien du dernier secteur.
- **Récupérer** (RECUP) : tout est lu avant d'écrire. Les secteurs perdus sont reliés entre eux, puis la fin de la place libre y mène, puis le SIR. Place libre abîmée : le SIR est d'abord mis à zéro secteur libre.
- **Remplacer** (COPY, SAVE) : le nouveau fichier est écrit sous le nom SQTEMP.TMP, puis l'ancien effacé, puis le nouveau renommé. L'un des deux est toujours entier.

## Densité, avec tous les moniteurs

**Cause.** La fonction 11 appelée avec B nul doit rendre les octets 0 à 3 de l'unité dans X et Y ; le moniteur d'origine laisse X et Y inchangés (mesure donnée par SPEC.md, section 11). Trois endroits lisaient la densité dans X : l'amorce, DENSITE (disques.inc) et FORMAT. Aucun ne se servait de Y. LINK ne lit que des secteurs de la piste 0 et du système, par le FMS : rien à y changer.

**Choix.** Le code ne demande plus la densité en cours ; il la trouve en essayant, et l'inversion (B non nul) est le seul changement employé.

- **Amorce** : lit le premier secteur du système ; en cas d'échec, inverse la densité, puis charge. Un échec qui a une autre cause finit par « SYSTEME ILLISIBLE » et laisse la densité inversée ; le démarrage suivant s'en remet.
- **Système** : DENS garde, pour chaque lecteur, la densité du dernier SIR lu ($FF : aucun). DENSITE n'inverse que si le nouveau SIR en demande une autre. La supposition peut être fausse (premier accès, FORMAT, programme qui a changé la densité) : DE00 et DE03 inversent alors sans toucher à DENS, et les deux s'accordent de nouveau.
- **FORMAT** : tant qu'aucune piste n'est bonne, une piste ratée est formatée une seconde fois dans l'autre densité. Une piste relue sans faute prouve la double densité : 32 secteurs ne tiennent pas en simple.
- FORMAT appelle encore la fonction 11 pour lire dans A le type de l'unité, avec B = $80 depuis la 0.28.0 : B nul inverse la densité (moniteur d'origine et SQLMON 2026.5), ce qui coûtait un essai de plus sur la piste 1.
- **Face, fonction 17** : le moniteur d'origine choisit la face d'après B, un numéro de secteur, et non d'après l'image (mesure donnée par SPEC.md) ; B restait à 1, les deux faces s'écrivaient l'une sur l'autre et FORMAT répondait « PISTE 0 MAUVAISE ». FORMAT donne maintenant dans B le premier secteur de la face : 1, puis 11 en piste 0 ou 17 ailleurs. C'est le seul appel de cette fonction. Le moniteur libre ignore B.

**Coût.** Démarrer une disquette en double densité à l'allumage prend 4,4 s de plus (7,8 s au lieu de 3,4 s jusqu'à l'invite) : c'est la lecture ratée en simple densité. Rien de plus en simple densité. Changer de disquette ne coûte rien de plus, sauf au premier accès après une supposition fausse, environ 4,3 s.

**Limite.** Si la piste 1 est mauvaise et que la double densité était déjà en cours, FORMAT la laisse formatée en simple densité. Elle est retirée de la place libre, donc sans effet pour SQLDOS, mais un programme qui lit toute la disquette n'y trouve aucun secteur.

**Essais.** Le groupe « densite » passe les mêmes cas avec le moniteur fourni, puis en remettant X et Y à leur valeur d'avant l'appel, puis à $FFFF, puis à 0 : démarrage à l'allumage et par D, à une et deux faces, dans les deux densités et d'une densité à l'autre ; CAT ; copies entre lecteurs de densités différentes ; FORMAT, les deux densités étant en cours, COPY, LINK et redémarrage ; piste 1 mauvaise. Il compte aussi les inversions : pas une de trop.
Le délai permis après un changement de disquette, dans « formats », passe de 6 à 3 s, pour que l'oubli de la densité du SIR se voie encore. Trois contre-épreuves remettent l'ancien usage de X, une par endroit.
Dans les trois modes qui imitent le moniteur d'origine, la face formatée est aussi choisie d'après B : face 1 au-delà de 10 en piste 0, de 16 ailleurs ; la disquette passe le contrôle complet de `disque.c`. Une contre-épreuve remet B à 1.

## Points de la spécification manquants ou contradictoires, et choix

1. **Lecteur vide.** Le moniteur rend le même état ($10) pour un lecteur vide et pour un secteur introuvable. Après un échec, DE00 lit le SIR pour les départager. Vide : B = $10 et C = 1 (C = 0 pour les autres erreurs) ; FMS en fait l'erreur 16. Coût : deux attentes de 2,7 s du moniteur ; les essais contrôlent moins de 10 s.
2. **DE09, disquette protégée ($0B).** SWI 13 rend Z = 1 et B = 0 même si la disquette est protégée, et rien d'autre ne le dit sans écrire. La réponse $0B est programmée mais ne peut pas arriver avec ce moniteur. FMS rend bien l'erreur 11, à la première écriture.
3. **Boucles.** La spécification demande de compter les secteurs. Pour un fichier, le contrôle du numéro d'enregistrement suffit : erreur 25 dès le premier secteur revu. Pour le répertoire, dont les numéros sont nuls, on compare à un repère déplacé aux rangs 1, 2, 4, 8... ; compter jusqu'à la capacité prendrait des minutes. Erreur 25 aussi.
4. **Densité.** Elle est déduite du SIR à chaque ouverture (10 secteurs par face : simple ; plus : double) et comparée à celle du SIR précédent du même lecteur, gardée par SQLDOS ; voir « Densité, avec tous les moniteurs ». DE00 et DE03 essaient l'autre densité si le secteur est introuvable.
5. **Protection contre la lecture** (octet 15, bit 5) : aucune erreur n'est prévue pour elle. Elle n'est pas appliquée.
6. **Erreur 19**, rang trop grand : l'octet 35 ne peut pas dépasser le tampon ; à la lecture, elle n'est jamais rendue (à l'écriture, voir 28).
7. **DE03 et DE06** : DE03 essaie l'autre densité si le secteur est introuvable, comme DE00. Il ne peut pas lire le SIR pour reconnaître un lecteur vide, X portant les données : B = $10 dans les deux cas. DE06 contrôle la somme du secteur, pas son contenu.
8. **Fonction 9** : place gardée (4 jusqu'à l'étape 3). **Fonction 22** : valable aussi pour un fichier séquentiel, relu depuis le début ; avant le premier enregistrement, erreur 24. **Fonction 21** sur un fichier séquentiel : erreur 18. **Fonction 4** sur un FCB qui n'est pas ouvert : erreur 13. **Fonction 15** (0.60.1) : lit le secteur suivant à chaque appel, comme FLEX ; jusque-là, elle finissait seulement le secteur courant. Écart connu : après la fonction 21 vers l'enregistrement 0, elle rend l'erreur 25 au lieu de lire le second secteur de la carte.
9. **FCB, octets 36-46** : le nom, après une recherche ; pendant la lecture du répertoire, le repère contre les boucles.
10. **Décalage CC1B** : ajouté aux adresses de chargement, pas à l'adresse de lancement. Remis à zéro avant chaque commande.
11. **Dates** : le démarrage demande JJ/MM/AA, la commande DATE prend mois,jour,année, comme écrit. DATE répond avec le mois en lettres pour lever le doute.
12. **Fin d'un champ** : GETFIL finit un nom à tout caractère qui ne peut pas y être, mais refuse « A.1.TXT » et « A.TXT.1B » ; GETHEX et INDEC s'arrêtent à tout caractère non alphanumérique (LIST en a besoin pour « 10-20 »). Les espaces et une virgule qui suivent sont passés.
13. **INCH** : l'écho saute les caractères de commande, sauf $08 et $0D, sinon ils agiraient sur l'écran.
14. **Erreur** : le reste de la ligne est abandonné. « NO LINK » rend 26 à l'appelant de DOCMND, « WHAT? » 21, « NOT THERE » 4.
15. **ERRORS.SYS et STARTUP.TXT** sont cherchés sur le lecteur des commandes. Si c'est lui qui est vide, le message est « DISK ERROR #16 » : relire un lecteur vide dépasserait dix secondes.
16. **LIST fichier,10** montre de la ligne 10 à la fin. **CAT** cache les fichiers protégés contre le catalogue.
17. **Fichier d'entrée** (CC26) : à sa fin, GETCHR rend un retour puis revient au clavier.
18. **DOCMND** : la commande appelée finit par WARMS, qui ferme tous les fichiers, donc aussi ceux de l'appelant. C'est ce que dit la spécification. DOCMND peut être imbriqué.

19. **Touche d'effacement** : $7F est rendu $08 en un seul endroit, la lecture de touche sans écho (D3E5), dont INCH, INCH2, GETCHR, D3FB et la question de la date se servent. En début de ligne, INBUFF renvoie le curseur à sa place par $09. Un $7F lu dans un fichier d'entrée reste $7F pour GETCHR ; INBUFF l'ignore, comme les autres caractères de commande.
20. **CC00 à $7F** : si un programme choisit $7F comme caractère d'effacement, INBUFF n'efface plus, puisque les entrées ne rendent jamais $7F. La spécification n'en parle pas ; non traité.
21. **Mots de la console**, D3E5 à D3FB : D3F3 contient $F100, l'entrée à chaud du moniteur. D3E7 mène à un RTI ; D3E9 à D3F1 et D3F5, à un RTS.

Étape 2 :

22. **Relire le SIR avant chaque prise de place** : il est relu à l'ouverture et avant chaque réécriture, pas à chaque secteur. Le relire à chaque secteur ajouterait deux déplacements de tête par secteur. Avant de récrire le SIR, SQLDOS contrôle que c'est toujours celui qu'il connaît (somme des octets 16 à 39) ; sinon erreur 10, sans toucher au SIR ni au répertoire.
23. **Ordre à la fermeture** : la spécification demande données, SIR, entrée. Le SIR passe ici avant le tout dernier secteur : son lien nul couperait la chaîne libre tant que le SIR y mène encore.
24. **Deux fichiers écrits en même temps sur la même disquette** : le SIR est récrit à chaque secteur pris. C'est plus lent.
25. **Place libre abîmée** (adresse impossible, lien manquant, boucle, nombre faux) : erreur 25, puis 7. Le reste de la place libre est abandonné ; si le fichier a déjà des secteurs, le SIR est récrit avec zéro secteur libre. Une boucle est reconnue sur les lecteurs 0 et 1, jusqu'à 2815 secteurs. Un secteur libre illisible donne l'erreur 10.
26. **Numéros des secteurs libres** : la section 2 les dit nuls, l'ordre d'effacement de la section 11 ne les remet pas à zéro. SQLDOS ne les récrit pas et ne s'y fie pas ; `disque.c` ne les contrôle plus.
27. **Effacer un fichier abîmé** : refusé, erreur 25, si son premier ou son dernier secteur ne sont pas ce que dit l'entrée. Relier une telle chaîne abîmerait la place libre. Un défaut au milieu n'est pas vu.
28. **Fonction 18** : rangs 0 à 3 refusés, erreur 19, car ils tiennent la chaîne ; erreur 24 si aucun enregistrement n'est dans le tampon. **Fonction 17** : tous les rangs.
29. **FCB sorti de la chaîne ou recouvert** : l'écriture est refusée (18), et la fermeture n'écrit rien (13). Le fichier reste vide.
30. **Espaces en attente** quand la disquette est pleine : la fermeture garde ce qui est écrit et rend l'erreur 7.
31. **Lecteur $FF** à l'écriture : lecteur 0.
32. **PUTCHR vers un fichier** : ni largeur, ni arrêt, ni zéros après CR LF.
33. **Fichiers vides** : COPY ne les copie pas, puisqu'un fichier jamais écrit disparaît ; il le dit.
34. **Extensions** : COPY et RENAME reprennent celle du premier fichier ; APPEND prend TXT ; LINK, SYS ; PROT n'en suppose pas.
35. **PROT** ajoute ses lettres à celles qui y sont ; X lève ce qui précède.
36. **Virgule en trop en fin de ligne** : acceptée, GETFIL et GETHEX la passent.
37. **Après une erreur** d'une commande, le reste de la ligne est abandonné, pour qu'un DELETE ne suive pas un COPY raté.
38. **COPY d'un disque à l'autre** : continue après un fichier source abîmé ou une copie protégée, s'arrête si la copie ne peut plus s'écrire.
39. **LINK** reconnaît un amorçage de SQLDOS aux octets 3 et 4, « SQ ». Une disquette faite avec l'étape 1 ne les a pas : LINK la refuse.
40. **FORMAT** emploie la mémoire des programmes de 0100 à 1BFF : un programme qui y était est perdu. Une disquette vierge et un lecteur vide ne se distinguent pas avant d'écrire.
41. **RECUP** emploie la mémoire des programmes de 0100 à 043F. Il laisse une piste entière si un de ses secteurs perdus est illisible, comme FORMAT ; il l'annonce de nouveau à chaque passage. Un fichier vide, laissé par une coupure, reste au catalogue : DELETE l'enlève.

Étape 3, les programmes d'époque :

42. **Méthode** : les mêmes touches envoyées à SQLDOS et à FLEX, disquettes copiées, textes affichés comparés. En cas d'écart, trace des appels aux entrées documentées et des réponses. Aucun désassemblage. Résultats, logiciel par logiciel : `docs/squale/logiciels.md`.
43. **Écarts gardés avec FLEX** : GETFIL refuse les lecteurs 4 à 9 ; GETHEX accepte les minuscules ; CC49 (casse des noms, commande CASE d'Introl) est sans effet ; un lecteur $FF n'est pas remplacé dans le FCB en cas d'erreur.
44. **FCB, octets 50-53** : pendant l'écriture, gardent l'ancien dernier secteur d'un fichier prolongé et celui qui le suivra.

## Défauts constatés dans les fichiers fournis

- **asm6809** n'écrit que des images de ROM, de $F000 à $FFFF, et sa liste coupe les données à cinq octets. Il n'a pas été modifié : `asmram.c` inclut son source tel quel et range le code ailleurs.
- **SWI 12** répond « bon » pour l'unité 2 sans cartouche ; ses secteurs sont alors pleins de $FF. SQLDOS en fait l'erreur 16.

## Limites

- Changer de disquette pendant qu'un fichier s'écrit : SQLDOS le voit avant de toucher au SIR ou au répertoire, mais un secteur de données a pu être écrit entre-temps sur la mauvaise disquette.
- Une coupure perd des secteurs (ni libres, ni dans un fichier) : RECUP les rend. Il lit toute la disquette : 44 s pour 780 secteurs qui se suivent, 147 s pour 1248 secteurs en morceaux, 157 s pour 80 pistes. Un fichier abîmé l'arrête ; il ne répare pas les fichiers.
- Les coupures sont essayées entre deux écritures, jamais au milieu d'un secteur.
- Durées mesurées dans l'émulateur, 102 secteurs : COPY 73 s vers l'autre lecteur, 89 s sur la même disquette, 53 s sans vérification. FORMAT : 129 s, dont l'essai de la piste 1 dans la mauvaise densité.
- Le moniteur ne voit une touche que si on l'interroge. PUTCHR le fait tous les quatre caractères, mais un appui bref pendant une lecture de disquette, une relance du moteur ou un défilement est perdu ; il faut insister. De même, ce qui est tapé pendant un chargement se perd.
- Une adresse hors de la disquette coûte environ 20 s avant l'erreur 9 : deux essais complets du moniteur.
- Un accès direct relit la carte à chaque fois : deux ou trois lectures par enregistrement.
- Cartouches (unité 2) : seul le cas de la cartouche absente est essayé.

## Vérifié, et non vérifié

Vérifié sur l'émulateur, avec des disquettes faites par `disque.c` : tous les groupes de `essai_dos.c`. La plupart des contrôles comptés sont les registres gardés, revus à chaque appel ; le nombre total ne mesure donc pas la couverture. La touche d'effacement et la flèche gauche sont essayées par la matrice du clavier, à l'invite et à la date, en comparant l'écran point par point avant et après. Vu aussi à l'écran, avec le programme `phosquale`, en 40 colonnes.

Étape 2, chaque fois avec le contrôle complet de `disque.c` : 671 opérations au hasard sur deux disquettes, comparées à un modèle ; 149 coupures, une avant chaque écriture de dix opérations, puis redémarrage et remplissage de la disquette ; disquettes pleine, protégée, à une face, en simple densité, de 80 pistes, répertoire plein, place libre abîmée de six façons, changée entre deux commandes et pendant une écriture. Une disquette de FORMAT vaut celle de `disque.c` secteur par secteur, et démarre après COPY et LINK. L'affichage en 64 colonnes, avec la ROM 2026.2, avait été regardé (CAT, COPY, DELETE) ; ce mode a été retiré de SQLMON 2026.5.

Non vérifié : le moniteur d'origine lui-même, dont les essais n'imitent que les deux écarts décrits ; il démarre les quatre sortes de disquettes d'après une mesure faite hors de ces essais, mais FORMAT n'y a pas été repassé depuis la correction de B (on suppose qu'il rend le type dans A, qu'il inverse la densité si B n'est pas nul, que la fonction 17 passe à la face 1 au-delà de 16 hors de la piste 0, où seule la limite de 10 est mesurée, et qu'il signale une lecture dans la mauvaise densité comme un secteur introuvable) ; une vraie machine, donc le formatage par un vrai WD1770 et la tenue de ses intervalles ; DE09 sur une disquette protégée ; l'usage réel des adresses DDFD et D82B ; une cartouche présente ; les lecteurs 2 et 3 configurés en disquettes.
