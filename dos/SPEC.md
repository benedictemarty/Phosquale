# SQLDOS, DOS libre du Squale, compatible FLEX 9 : spécification

Sert à écrire, **sans avoir vu FLEX ni aucun de ses programmes**, un système de disquettes qui lit et écrit les disquettes FLEX et rend les mêmes services aux programmes. Elle décrit
ce qu'un programme ou une disquette laisse constater, jamais comment l'original s'y prend. Origine de chaque point :

- **[D]** manuels publics de Technical Systems Consultants (guide du programmeur, manuel de l'utilisateur, 1979), résumés ici avec d'autres mots ;
- **[O]** observé de l'extérieur : organisation d'une disquette FLEX du Squale, adresses que les programmes d'époque utilisent ;
- **[C]** choix fait ici.

Celui qui programme ne reçoit que ce fichier, `MONITEUR.md` (les services de la ROM), `MATERIEL.md`, l'assembleur et l'émulateur. Les messages, le titre et la présentation des
commandes sont les nôtres ; ne pas reprendre ceux de l'original, sauf ceux donnés ici.

Étapes : **1** lire (démarrer, catalogue, montrer un fichier, lancer un programme) ; **2** écrire (copier, effacer, renommer, formater) ; **3** le reste. La mention [é2] ou [é3] marque
ce qui peut attendre ; le reste est de l'étape 1. Prévoir la place et les adresses dès le début.

## 1. Mémoire [D]

| Adresses | Usage |
|---|---|
| 0000-BFFF | programmes ; MEMEND vaut $BFFF au départ |
| C000-C07F | pile, S = $C07F au départ et à chaque retour à chaud |
| C080-C0FF | ligne de commande, 128 octets |
| C100-C6FF | commandes chargées de la disquette |
| C700-C83F | réservé (file d'impression de l'original) : à zéro, ne pas y mettre de code ; des programmes y lisent C719 et C71B et s'attendent à une file vide [O] |
| C840-C97F | FCB du système, 320 octets |
| C980-CBFF | tampons du système |
| CC00-D3FF | DOS |
| D400-DDFF | gestion des fichiers, « FMS » |
| DE00-DFFF | accès aux disques |

$E000-$E5FF est de la RAM libre d'après le moniteur, utilisable en dernier recours [C]. $E600-$EFFF appartient au moniteur, $F000 et au-delà : puces et ROM. Le système doit marcher
avec n'importe quel moniteur qui respecte `MONITEUR.md` : n'employer que ses entrées documentées, pas ses variables ni les puces.

## 2. Disquette [D] [O]

Secteurs de 256 octets, numérotés à partir de 1 ; les secteurs de la face 1 continuent la numérotation de la face 0. Disquette du Squale observée : 40 pistes, 2 faces ; piste 0 en simple
densité, 10 secteurs par face (1 à 20) ; pistes 1 à 39 en double densité, 16 par face (1 à 32). D'autres sont en simple densité partout (10 par face), ou à une face : le SIR donne la dernière piste et le nombre
de secteurs par piste. Entrelacement observé : piste 0, 1 8 5 2 9 6 3 10 7 4 ; autres, 1 14 11 8 5 2 15 12 9 6 3 16 13 10 7 4.

Une adresse de disque est un couple piste, secteur ; 0,0 : aucune.

**Piste 0** : secteurs 1 et 2 amorçage ; 3 SIR ; 4 inutilisé ; de 5 au dernier : répertoire, chaîné.

**SIR** (piste 0, secteur 3), octets :

| Octets | Contenu |
|---|---|
| 0-15 | 0 |
| 16-26 | nom de volume, 11 caractères, complété par des zéros |
| 27-28 | numéro de volume |
| 29-30 | premier secteur libre |
| 31-32 | dernier secteur libre |
| 33-34 | nombre de secteurs libres |
| 35-37 | date de création : mois, jour, année sur deux chiffres, en binaire |
| 38 | dernière piste |
| 39 | dernier secteur d'une piste (les deux faces) |

**Tout secteur, sauf l'amorçage** : 0-1 adresse du suivant (0,0 au dernier), 2-3 numéro d'enregistrement dans le fichier (1 au premier secteur de données ; 0 dans les secteurs libres,
le répertoire et la carte d'un fichier direct), 4-255 données.

**Répertoire** : les octets 4 à 15 ne servent pas ; puis dix entrées de 24 octets à partir de 16. Premier octet d'une entrée : 0, jamais servie (les suivantes non plus) ; bit 7 à 1, effacée.

| Octet | Contenu de l'entrée |
|---|---|
| 0-7 | nom, complété par des zéros |
| 8-10 | extension, de même |
| 11 | protections : bit 7 écriture, 6 effacement, 5 lecture, 4 catalogue |
| 12 | 0 |
| 13-14 | premier secteur |
| 15-16 | dernier secteur |
| 17-18 | nombre de secteurs, carte comprise |
| 19 | 0 fichier séquentiel ; sinon (2) fichier direct |
| 20 | 0 |
| 21-23 | date : mois, jour, année |

**Place libre** : une chaîne. Écrire prend en tête ; effacer un fichier raccroche toute sa chaîne à la fin. Quand le répertoire est plein, il s'agrandit d'un secteur pris dans la place libre. [é2]

**Fichier direct** : ses deux premiers secteurs sont la carte : à partir de l'octet 4, des groupes de trois octets, piste, secteur, nombre de secteurs qui se suivent (dans l'ordre des
numéros, en passant à la piste suivante après le dernier secteur) ; un groupe nul termine. Les données viennent ensuite, à partir de l'enregistrement 1. [O]

**Fichier texte** : lignes finies par $0D, sans $0A. $00 et $18 sont sautés à la lecture. $09 suivi d'un nombre de 2 à 127 : autant d'espaces. Rien ne marque la fin : c'est l'erreur 8.

**Fichier binaire** : une suite de blocs. $02, adresse (2), nombre d'octets (1), données. $16, adresse (2) : lancement ; le dernier compte. Tout autre octet entre deux blocs, zéro de remplissage compris, est sauté.

## 3. FCB, 320 octets [D]

| Octet | Contenu |
|---|---|
| 0 | fonction demandée |
| 1 | erreur |
| 2 | 0 fermé, 1 ouvert en lecture, 2 en écriture, 3 en mise à jour [C pour 3] |
| 3 | lecteur, 0 à 3 ; $FF : les chercher tous |
| 4-27 | entrée de répertoire : nom 4-11, extension 12-14, protections 15, début 17-18, fin 19-20, taille 21-22, carte 23, date 25-27 |
| 28-29 | adresse des octets 28-29 du FCB ouvert suivant, 0 au dernier |
| 30-31 | piste et secteur du tampon |
| 32-33 | numéro d'enregistrement |
| 34 | place du prochain octet dans le secteur, de 4 à 255, puis 0 |
| 35 | place demandée, accès direct |
| 36-46 | nom cherché : y reste après une recherche, fichier trouvé ou absent, et après un effacement [O] |
| 47-49 | entrée de répertoire courante : piste, secteur, place |
| 50-52 | première entrée effacée trouvée |
| 53-63 | nouveau nom, pour renommer |
| 59 | compression : 0 texte, $FF binaire, autre valeur : espaces en cours |
| 64-319 | tampon du secteur |

Un FCB n'a pas besoin d'être préparé, sauf les octets nécessaires à la fonction. Il peut être n'importe où en RAM, hors de la page 0.

## 4. FMS [D]

| Adresse | Entrée |
|---|---|
| D400 | initialise |
| D403 | ferme tous les fichiers. Z = 1 si bon ; sinon Z = 0 et X = le FCB en cause |
| D406 | exécute la fonction du FCB en X |
| D409-D40A | adresse des octets 28-29 du premier FCB ouvert, 0 si aucun |
| D40B-D40C | dernier FCB traité |
| D435 | vérification après écriture, non nul au départ |

D406 garde B, X, Y et U. Z = 1 si tout va bien ; sinon Z = 0 et le numéro d'erreur dans l'octet 1. A : octet lu ou à écrire.

| N° | Fonction |
|---|---|
| 0 | octet suivant, lu dans A ou écrit depuis A selon l'ouverture ; la fonction reste 0. Compression des espaces si l'octet 59 n'est pas $FF. Fin : erreur 8 |
| 1 | ouvre en lecture ; octet 59 à 0, fonction à 0 au retour. Un fichier direct est placé après sa carte |
| 2 | ouvre en écriture un fichier neuf : erreur 3 s'il existe. Fonction et octet 59 à 0 au retour. Octet 23 mis non nul par l'appelant juste après : fichier direct [é2] |
| 3 | ouvre en mise à jour, le premier enregistrement déjà lu, place 4 [O] : lecture séquentielle ou directe, écriture directe, pas d'agrandissement par cette voie ; voir « Prolonger » [é2] |
| 4 | ferme. En écriture : complète le dernier secteur par des zéros, l'écrit, met à jour le répertoire et le SIR ; fichier jamais écrit : son nom disparaît |
| 5 | revient au début (lecture seule) ; fonction à 0 |
| 6 | ouvre le répertoire du lecteur ; pas besoin de fermer |
| 7 | entrée suivante, effacées et vides comprises, dans 4-27 ; 47-49 la désignent ; fin : erreur 8 |
| 8 | récrit l'entrée courante [é2] |
| 9 | lit le secteur désigné par 30-31 ; l'octet 34 n'est pas changé [O] |
| 10 | écrit le secteur désigné par 30-31 [é2] |
| 12 | efface le fichier nommé [é2] |
| 13 | renomme en 53-63, nom et extension donnés [é2] |
| 15 | en lecture et en mise à jour : lit tout de suite le secteur suivant, à chaque appel, place 4 ; juste après l'ouverture ou la fonction 5, le premier enregistrement (d'un fichier direct, le premier après la carte) ; après le dernier : erreur 8 [O]. En écriture : termine le secteur en le complétant par des zéros ; sans effet si rien n'y a été écrit |
| 16 | lit le SIR du lecteur dans le tampon |
| 17 | lit dans A l'octet de rang 35 du tampon |
| 18 | y écrit A (mise à jour seulement) [é2] |
| 20 | lecteur suivant : octet 3 à $FF donne 0, 0 donne 1, C = 0 ; à partir de 1, inchangé, C = 1, erreur 16 |
| 21 | va à l'enregistrement 32-33 d'un fichier direct ; 0 : premier secteur de la carte ; au-delà du dernier : erreur 24 |
| 22 | recule d'un enregistrement |
| 11 | écrit au répertoire l'entrée d'un fichier ouvert en écriture ; sinon erreur 18 [O, pour UNDELETE ; l'erreur 18 : C] |
| 14, 19, et au-delà de 22 | erreur 1 |

Un secteur de mise à jour modifié est récrit dès qu'on le quitte ou qu'on ferme.

Erreurs : 1 fonction, 2 FCB déjà ouvert, 3 existe déjà, 4 introuvable, 7 disquette pleine, 8 fin de fichier, 9 lecture, 10 écriture, 11 protégé contre l'écriture, 12 protégé contre
l'effacement, 13 FCB étranger à la chaîne, 16 lecteur absent, 18 fichier mal ouvert pour cette opération, 19 rang trop grand, 21 nom incorrect, 23 carte trop petite, 24 enregistrement inexistant,
25 enregistrement qui ne porte pas le bon numéro, 26 commande mal écrite, 27 interdit pendant une impression, 28 matériel. 5, 6, 14, 15, 17, 20, 22 : réservées.

## 5. DOS : variables [D]

| Adresse | Contenu | Départ |
|---|---|---|
| CC00 | caractère d'effacement arrière | $08 |
| CC01 | caractère d'annulation de la ligne | $18 |
| CC02 | séparateur de commandes sur une ligne | $3A |
| CC03 | lignes par page, 0 sans limite | 0 |
| CC04 | caractères par ligne, 0 sans limite | 0 |
| CC05 | zéros envoyés après CR LF | 0 [C] |
| CC06 | tabulation | 0 |
| CC07 | écho de l'effacement ; si lui et CC00 valent $08, envoyer d'abord un espace | $08 [C] |
| CC08 | lignes blanches après une page | 0 |
| CC09 | 0 : attendre à chaque page | $FF |
| CC0A | caractère d'arrêt de l'affichage | $1B |
| CC0B, CC0C | lecteur des commandes, lecteur de travail, $FF tous | 0, 0 |
| CC0E-CC10 | date : mois, jour, année | 0 |
| CC11 | dernier caractère non alphanumérique rencontré | |
| CC12-CC13 | table des commandes du programmeur, 0 aucune | 0 |
| CC14-CC15 | prochain caractère de la ligne | |
| CC16-CC17 | où aller si Ret est tapé pendant un arrêt | CD03 |
| CC18, CC19 | caractère courant, précédent | |
| CC1A | ligne dans la page | |
| CC1B-CC1C | décalage ajouté aux adresses de chargement | 0 |
| CC1D | non nul si une adresse de lancement a été trouvée | |
| CC1E-CC1F | cette adresse | |
| CC20 | dernière erreur annoncée | |
| CC21 | non nul : PUTCHR ignore largeur et arrêt | 0 |
| CC22, CC23 | non nul : PUTCHR passe par OUTCH2, GETCHR par INCH2 | 0 |
| CC24-CC25, CC26-CC27 | FCB de sortie, d'entrée, 0 aucun | 0 |
| CC28 | non nul pendant DOCMND | 0 |
| CC29 | colonne ; un caractère de commande la remet à 0 | |
| CC2B-CC2C | MEMEND | $BFFF |
| CC2D-CC2E | nom du fichier des messages d'erreur, 11 octets, 0 : ERRORS.SYS | 0 |
| CC2F | non nul : montrer ce qui est lu d'un fichier d'entrée | $FF |
| CCC0-CCD7 | imprimante : initialiser. `PRINT.SYS` y envoie un octet nul : le SQMON V2R1 n'imprime rien tant qu'aucun octet n'a été acquitté depuis l'allumage [O] | RTS |
| CCD8-CCE3 | imprimante : N = 1 si prête, tous registres gardés | |
| CCE4-CCF7 | imprimante : envoyer A ; garde B, X, Y, U. Premier octet $39 tant qu'aucun pilote n'est chargé | $39 |
| CCFC | non nul pendant une impression de fond | 0 |

CC0D, CC2A, CC30-CC4D : libres pour les programmes du système ; CC0D, CC35, CC3D et CC41 sont touchés par des programmes d'époque [O] : rien d'important là, ni en C74C, D754, DDA2 (à
garder comme octets sans effet). Des programmes appellent aussi DDFD et chargent la constante D82B : rôle inconnu, à étudier à l'étape 3 ; un RTS en DDFD.

## 6. DOS : entrées [D]

Y et U sont toujours gardés ; A, B et X sont perdus, sauf mention contraire. Chaque entrée est un JMP de trois octets.

| Adresse | Nom | Effet |
|---|---|---|
| CD00 | COLDS | départ à froid, appelé par l'amorçage |
| CD03 | WARMS | retour des commandes (par JMP) : pile, RSTRIO, fermeture des fichiers ; si CC11 est le séparateur, commande suivante de la ligne ; sinon nouvelle ligne, ou retour à l'appelant de DOCMND |
| CD06 | RENTER | reprend la ligne en cours sans rien réinitialiser (par JMP) : sert aux commandes qui en précèdent une autre |
| CD09, CD0C | INCH, INCH2 | attend une touche, dans A, avec écho. L'adresse de INCH peut être changée par un programme, celle de INCH2 jamais |
| CD0F, CD12 | OUTCH, OUTCH2 | affiche A. De même. L'adresse est aux octets CD10-CD11 et CD13-CD14 |
| CD15 | GETCHR | touche ou octet du FCB d'entrée ; CC1A à 0 ; garde B, X |
| CD18 | PUTCHR | affiche A en respectant largeur, arrêt, FCB de sortie ; garde B, X |
| CD1B | INBUFF | lit une ligne dans C080, 127 caractères et $0D ; CC14 au début. Effacement et annulation ; les autres caractères de commande sont ignorés, sauf LF, rangé comme un espace et montré comme un retour à la ligne |
| CD1E | PSTRNG | va à la ligne puis affiche le texte en X fini par $04 ; garde B |
| CD21 | CLASS | C = 0 si A est une lettre ou un chiffre, sinon C = 1 et A dans CC11 ; garde tout |
| CD24 | PCRLF | va à la ligne. Avant : si l'arrêt a été demandé ou si la page est pleine et CC09 nul, attend l'arrêt (continuer) ou Ret (CC11 à 0, JMP par CC16) ; après une page, CC08 lignes blanches. Garde X |
| CD27 | NXTCH | caractère suivant de la ligne : l'ancien dans CC19, le nouveau dans CC18 et A ; plusieurs espaces n'en font qu'un ; ne dépasse ni $0D ni le séparateur ; finit par CLASS. Garde B, X |
| CD2A | RSTRIO | remet INCH, OUTCH, CC22 à CC27 ; garde A, B |
| CD2D | GETFIL | lit un nom de fichier de la ligne dans le FCB en X ; sans lecteur donné, celui de travail ; sans extension, zéros. C = 1 et erreur 21 si mal écrit. CC14 après le séparateur, sauf fin de ligne. Garde X |
| CD30 | LOAD | charge le fichier binaire ouvert dans C840, avec le décalage CC1B ; CC1D, CC1E ; ferme. Erreur : l'annonce et va à WARMS |
| CD33 | SETEXT | si le FCB en X n'a pas d'extension, met celle du code A : 0 BIN, 1 TXT, 2 CMD, 3 BAS, 4 SYS, 5 BAK, 6 SCR, 7 DAT, 8 BAC, 9 DIR, 10 PRT, 11 OUT ; autre : rien. Garde X |
| CD36 | ADDBX | X = X + B, sans signe |
| CD39 | OUTDEC | affiche en décimal les deux octets en X ; B nul : sans zéros de tête, sinon des espaces à leur place |
| CD3C | OUTHEX | affiche l'octet en X, deux chiffres ; garde B, X |
| CD3F | RPTERR | annonce l'erreur du FCB en X : CC20, RSTRIO, puis le message du fichier des erreurs, sinon « DISK ERROR #n » |
| CD42 | GETHEX | nombre hexadécimal de la ligne, dans X, 16 bits du bas. C = 0 et B non nul si trouvé ; séparateur tout de suite : C = 0, B = 0, X = 0 ; caractère faux : sauter jusqu'au séparateur, C = 1. CC14 comme GETFIL |
| CD45 | OUTADR | affiche les deux octets en X, quatre chiffres |
| CD48 | INDEC | comme GETHEX, en décimal |
| CD4B | DOCMND | exécute la ligne déjà rangée en C080 (CC14 au début, $0D à la fin) et revient par RTS, B = erreur ou 0 |
| CD4E | STAT | Z = 0 si une touche attend ; garde tous les registres |

**Adresses de la console** [D] : mots rangés à place fixe, que des programmes appellent par saut indirect. D3E5 touche sans écho ; D3F3 entrée du moniteur ; D3F7 teste une touche, Z = 0 si oui ; D3F9 affiche A ; D3FB touche avec écho. Mêmes registres gardés que INCH, STAT, OUTCH. Les mots D3E7 à D3F1 et D3F5 (interruptions, minuterie, initialisation) : un simple RTS, ou RTI pour D3E7 [C].

**Touche d'effacement** : celle du Squale envoie $7F, la flèche gauche $08. INCH, INCH2, GETCHR et l'adresse rangée en D3E5 rendent $08 pour $7F, avec l'écho de $08 quand il y en a un : les programmes d'époque n'attendent que $08 [C ; FLEX rend $7F, et ne l'accepte que dans INBUFF]. Un $7F lu dans un fichier d'entrée n'est pas changé [C].

**Nom de fichier** : [lecteur.]nom[.extension] ou nom[.extension][.lecteur]. Nom de 8 caractères au plus, extension de 3 ; ils commencent par une lettre et continuent par lettres, chiffres, - et _.
Minuscules mises en majuscules [C]. Séparateurs entre les champs d'une commande : espace ou virgule.

**Fichier des messages** : fichier direct ; messages de 63 caractères, quatre par secteur ; le message n est à l'enregistrement (n - 1) / 4 + 1, au rang (n - 1) mod 4 x 63 + 4. Les textes livrés sont à nous, en français.

## 7. DOS : invite et commandes

- Démarrage : titre `SQLDOS 2026.1 PAR BMARTY - EUPL 1.2` [C], date demandée au format JJ/MM/AA, Ret pour passer (reprendre celle du moniteur si son drapeau le permet) ; puis, s'il existe, le fichier STARTUP.TXT dont la première
  ligne est exécutée comme si elle avait été tapée. [D pour STARTUP]
- Invite « +++ », ligne annulée « ??? ». Commande : le premier nom ; extension CMD par défaut, lecteur des commandes ; chargée dans C840 par LOAD, lancée par JMP, CC14 sur le premier paramètre. [D]
- Ordre de recherche : commandes résidentes, table du programmeur (nom, 0, adresse ; 0 à la fin), disquette. [D]
- Messages : « WHAT? » nom incorrect, « NOT THERE » introuvable, « NO LINK » pas d'adresse de lancement. [D]
- Résidentes : `GET fichier[,fichier...]` charge sans lancer, extension BIN ; `MON` rend la main au moniteur, CD03 y ramène. [D]
- Arrêt : la touche d'arrêt suspend l'affichage à la fin de la ligne ; la même continue, Ret abandonne. [D]

Commandes sur disquette, chacune à $C100, la première instruction un BRA suivi d'un octet de version ; ne pas dépasser C6FF ; finir par JMP CD03 ; n'employer que les entrées ci-dessus :

| Commande | Effet |
|---|---|
| CAT [lecteurs][,débuts de nom ou .extension] | par lecteur : numéro, nom et numéro de volume, puis nom, extension, taille, protections (D, W), secteurs libres. Présentation libre, lisible en 40 colonnes [C] |
| LIST fichier[,première[-dernière]][,+N] | montre un fichier texte ; +N numérote les lignes |
| JUMP adresse | saute à une adresse |
| DATE [mois,jour,année] | montre ou change la date |
| ASN [W=n][,S=n] | lecteurs de travail et des commandes, A : tous |
| VERSION fichier | montre l'octet de version d'une commande |
| TTYSET | réglages CC00-CC0A [é2] |
| COPY, DELETE, RENAME, SAVE, BUILD, APPEND, PROT, VERIFY, LINK, FORMAT | [é2] |
| EXEC, P, O, I | [é3] |

## 8. Accès aux disques [D]

Entrées à partir de DE00, JMP de trois octets, appelées par JSR ; X, Y et U gardés ; Z = 0 et B = état du contrôleur en cas d'erreur.

| Adresse | Effet |
|---|---|
| DE00 | lit piste A, secteur B vers X (un tampon de 256 octets) |
| DE03 | écrit, de même [é2] |
| DE06 | vérifie le secteur qui vient d'être écrit [é2] |
| DE09 | X = FCB : lecteur de son octet 3, retour en piste 0. Protégé : B = $0B, C = 0, Z = 0. Absent : B = $0F, C = 1, Z = 0 |
| DE0C | X = FCB : choisit le lecteur |
| DE0F | X = FCB : prêt ? Z = 1 et C = 0 ; sinon Z = 0 et C = 1. Lecteurs 0 et 1 toujours prêts |
| DE12 | même chose |

- Passer par les SWI 11 à 16 du moniteur. Changer de lecteur souvent (deux fichiers sur deux lecteurs) doit marcher sans perdre la piste.
- **Densité** : au premier accès à une disquette, ou après une erreur « secteur introuvable » ailleurs qu'en piste 0, essayer l'autre densité (SWI 11) avant d'abandonner. La disquette peut être changée à tout moment entre deux commandes. [C]
- FMS réessaie plusieurs fois, avec un retour en piste 0, avant l'erreur 9 ou 10. Ne jamais rester bloqué si le lecteur est vide : erreur 16, en moins de dix secondes. [C]
- **Prudence** [C] : avant toute écriture dans la place libre, contrôler que l'adresse prise est dans les limites du SIR et hors de la piste 0 ; sinon erreur, sans écrire. Une chaîne qui boucle ne doit jamais bloquer le système :
  une disquette d'époque en contient une [O]. Compter les secteurs parcourus et s'arrêter au-delà de ce que la disquette peut contenir.

## 9. Amorçage

Le moniteur charge piste 0, secteur 1 en $C100 et y saute (registres : voir `MONITEUR.md`). Le secteur charge le reste s'il en a besoin, puis le fichier du système, de format binaire ordinaire, dont l'adresse de
début est écrite dans le secteur 1 aux octets 5 (piste) et 6 (secteur) [O] ; il saute à son adresse de lancement, CD00. En cas d'erreur : un message court et retour au moniteur. Le nom du
fichier du système est libre, extension SYS.

## 10. Outils et livraison

- `disque.c`, programme de l'ordinateur hôte : crée une disquette vide au format de la section 2 (40 pistes, 2 faces, piste 0 en simple densité, le reste en double, entrelacement donné), y range des fichiers (texte converti,
  avec compression des espaces ; binaire tel quel), fait le lien d'amorçage, liste et contrôle une disquette (chaînes, place libre, tailles, numéros). Format de fichier : celui que l'émulateur accepte.
- Sources en assembleur pour `asm6809`, en français, sous EUPL 1.2, commentaires utiles seulement.
- `essai_dos.c` : essais automatiques, avec l'émulateur relié au programme, chaque fonction du FMS, chaque entrée du DOS et chaque commande ; disquettes d'essai faites par `disque.c`, jamais autre chose.
- `JOURNAL.md` : choix, écarts, limites, place libre dans chaque zone.

## 11. Étape 2 : écrire

### Densité, avec tous les moniteurs

Mesuré le 2026-12-28 : avec le moniteur d'origine 2R1, la fonction 11 appelée avec B nul laisse X et Y inchangés. L'amorce y lit la densité : une disquette en double densité ne démarre donc pas avec ce moniteur.
L'amorce et le système ne doivent plus rien attendre de X ni de Y au retour de cette fonction ; ils trouvent la densité autrement, par exemple en essayant une lecture dans chaque densité. Les deux moniteurs doivent
démarrer les disquettes en simple et en double densité, à une et à deux faces, à l'allumage comme par la commande D.

Précisé le 2026-12-29 : c'est le bit 7 de B qui compte. À 1, la fonction 11 rend X et Y et ne change rien ; à 0, **B nul compris**, elle inverse la densité. Pour lire le type d'une unité, appeler avec B = $80.

Mesuré le 2026-12-28, moniteur d'origine : la fonction 17 choisit la face d'après B, et non d'après l'image. B est un numéro de secteur : jusqu'à 10, face 0 ; à partir de 11, face 1, en piste 0. FORMAT doit donc
toujours donner dans B le numéro du premier secteur de la face à formater ; le moniteur libre ignore B et regarde l'image, les deux s'accordent alors.

### Règles de sûreté [C]

- Un programme arrêté au mauvais moment ne doit jamais rendre une disquette illisible, au pire perdre le fichier en cours. Ordre à la fermeture d'un fichier neuf : données, puis SIR (place libre raccourcie), puis entrée du répertoire. À l'effacement : entrée marquée, puis fin de la chaîne libre reliée, puis SIR.
- Relire le SIR avant chaque prise de place : la disquette a pu changer entre deux commandes. Plusieurs fichiers ouverts en écriture sur la même disquette doivent donner des chaînes séparées.
- Contrôler chaque adresse avant d'écrire (section 8). Chaîne libre abîmée : erreur 25 ou 10, sans rien écrire. Disquette pleine : erreur 7 ; ce qui est déjà écrit reste fermable et lisible.
- Disquette protégée : erreur 11 dès l'ouverture en écriture ou à la première écriture ; rien ne change, ni à l'écran ni sur la disquette, à part le message.
- D435 non nul : chaque secteur écrit est vérifié (DE06). Échec répété : erreur 10.
- WARMS ferme les fichiers restés ouverts ; un fichier en écriture est alors terminé proprement.
- Date des fichiers : CC0E-CC10. Date nulle : la laisser nulle.

### Précisions du FMS

- Écriture : octets 17-20 et 21-22 de l'entrée justes à la fermeture ; numéros d'enregistrement à partir de 1 ; les protections d'un fichier neuf sont nulles. Compression en écriture : une suite de 2 à 127 espaces devient $09 et son nombre ; un espace seul reste tel quel. $00 et $18 ne sont pas filtrés en écriture. [D]
- Fichier direct neuf : octet 23 mis non nul entre l'ouverture et le premier octet écrit ; deux secteurs de carte pris en tête, à zéro, puis les données. Suite de secteurs coupée : nouveau groupe. Carte pleine : erreur 23. [D]
- Effacer : refusé avec l'erreur 12 si un des bits 7 ou 6 est mis ; écrire dans un fichier protégé contre l'écriture : erreur 11. Fichier ouvert ailleurs : erreur 2 [C].
- Renommer : le nouveau nom, octets 53-63, ne doit pas exister (erreur 3) ; extension nulle : garder l'ancienne [C]. Fichier protégé contre l'écriture : erreur 11 [C].
- Mise à jour (3) : fonctions 0 en lecture, 17, 18, 21, 22, 15, 5. Au-delà du dernier enregistrement : erreur 24.
- Fonction 8 : récrit l'entrée 4-27 à la place 47-49. Fonction 10 : écrit les 256 octets du tampon tels quels.
- Répertoire plein : un secteur libre de plus, mis à zéro, relié au dernier [D]. Réutiliser d'abord la première entrée effacée.

### Ce que des programmes d'époque attendent en plus [O]

Constaté en traçant leurs appels aux entrées documentées et les réponses de FLEX, sans lire leur code ni le sien.

- **Prolonger** (XBASIC) : fichier ouvert (1 ou 3), dernier enregistrement dans le tampon, puis octet 2 mis à 2 par le programme : les fonctions 0 et 15 ajoutent à la suite, 4 ferme. Vaut pour un fichier séquentiel ou direct. Pas sur le dernier enregistrement : erreur 18 ; protégé : 11 ; ouvert ailleurs : 2 [C].
- **Octet 2 à $83** (XBASIC) : mise à jour dont le tampon a été modifié par le programme lui-même ; il est récrit en quittant le secteur, et l'octet 2 redevient 3.
- **Octet 23** : 2 après la fermeture d'un fichier direct neuf.
- **Tableau virtuel** (SBASIC 2.37, `OPEN` puis `DIM#1`) : ouvre en lecture, met lui-même l'octet 2 à 3, puis passe de la carte aux données par la fonction 15, sans avoir rien lu.
- **Numéro 32-33 d'un fichier direct lu à la suite** : FLEX y compte les deux secteurs de carte (3 au premier enregistrement), mais pas après la fonction 21. SQLDOS donne 1 dans les deux cas [C].
- **Fonctions 15, 21 et 22** : l'octet 0 vaut 0 au retour, en erreur aussi. **Fonctions 1 à 3** : A contient le mode.
- **Fonctions 16 puis 7** (TEST, VALIDATE) : la fonction 7 rend dans 4-27 les octets 16 à 39 du SIR.
- **Retour au début sans fonction 5** (RELASMB) : premier secteur en 30-31, octets 32-33 à 0, octet 34 à 4 ; la lecture suivante relit ce secteur. Après la fonction 9, la suite se lit d'après le numéro du secteur chargé, et non d'après 32-33. À la fin du fichier, 32-33 avance quand même d'un.
- **D409** : le premier FCB ouvert est en tête, le dernier ouvert en bout de chaîne.
- **GETFIL** : espaces de tête sautés ; tout caractère qui ne peut pas être dans un nom le termine. **PCRLF** rend A = 0 et Z = 1 ; **GETCHR**, Z = 1 ; **SETEXT**, B = 0 et Z = 1 si l'extension vient d'être mise.
- **DOCMND** lit la ligne là où CC14 la désigne, même hors de C080 (XBASIC). **WARMS** avec CC11 égal au séparateur : la commande suivante commence un caractère après CC14 (Introl C le laisse en C07F).

### Fichier de sortie

PUTCHR avec CC24-CC25 non nul écrit dans ce FCB, ouvert par l'appelant. Le chemin de l'écran n'est alors pas pris. Erreur : l'annoncer et aller à WARMS.

### Commandes

Même cadre qu'à la section 7. Extension par défaut et questions en français. Une réponse autre que O (ou o) à une question abandonne. Une commande finit par un message court disant ce qui a été fait. Toute faute d'écriture dans la ligne : erreur 26, sans rien toucher. [syntaxe D, textes C]

| Commande | Effet |
|---|---|
| SAVE fichier,début,fin[,lancement] | mémoire vers fichier binaire, adresses en hexadécimal, extension BIN ; existe déjà : demander avant de remplacer. Ne peut pas ranger C100-C6FF, qu'elle occupe |
| BUILD fichier | texte tapé ligne par ligne, extension TXT ; invite « = » ; une ligne « # » termine |
| COPY fichier,fichier ; COPY fichier,lecteur ; COPY lecteur,lecteur[,débuts de nom ou .extension] | garde date, protections et nature directe. Existe déjà : demander. Même disquette pour source et copie : permis si les noms diffèrent. Contenu copié sans le changer, compression comprise. Erreur en route : le fichier incomplet est effacé et annoncé |
| DELETE fichier[,fichier...] | extension obligatoire ; demande une fois par fichier |
| RENAME ancien,nouveau | extension de l'ancien par défaut pour le nouveau |
| APPEND fichier,fichier[,fichier...],résultat | bout à bout, textes ou binaires ; le résultat ne doit pas exister |
| PROT fichier,lettres | D effacement, W écriture, C catalogue, X lève tout ; plusieurs lettres possibles |
| VERIFY [ON ou OFF] | règle ou montre D435 |
| LINK fichier | rend la disquette amorçable avec ce système : octets 5 et 6 du secteur 1 ; refuser si le secteur 1 n'est pas un amorçage de SQLDOS |
| FORMAT lecteur[,nom][,numéro] | disquette neuve, format de la section 2 ; deux confirmations, la seconde en tapant FORMAT ; montre le nom du volume qui va disparaître s'il y en a un. Refuser le lecteur dont la commande a été chargée. Vérifier chaque secteur ; piste mauvaise : retirer ses secteurs de la place libre ; piste 0 mauvaise : abandon. Écrit un amorçage de SQLDOS sans système, qui dit « PAS DE SYSTEME » |
| RECUP lecteur | rend libres les secteurs qui ne sont ni libres, ni dans un fichier [C]. Lit d'abord toute la disquette ; un fichier ou le répertoire abîmé : rien n'est touché. Place libre abîmée : refaite. Demande avant d'écrire. Une piste où un secteur perdu est illisible est laissée. Refuse, erreur 2, si un fichier est ouvert. Emploie la mémoire des programmes de 0100 à 043F |
| NET [[http://]hôte[:port]/chemin] ; NET OFF | branche ou débranche N: [C] ; voir section 12. Le reste de la ligne lui appartient, « : » compris |
| TTYSET [XX=valeur...] | BS, DL, EL, DP, WD, NL, TB, BE, EJ, PS, ES pour CC00 à CC0A dans cet ordre ; sans paramètre : montre tout. PS=Y ou N ; DP et WD en décimal ; caractères en hexadécimal |

Avec le moniteur libre, SWI 17 choisit la face d'après le premier numéro de secteur trouvé dans l'image de piste : au-delà du nombre de secteurs par face, c'est la face 1. Une image par face, donc deux appels par piste ; image de 6 Kio environ en double densité.

Place : si D400-DDFF ne suffit pas, E000-E5FF est permis pour du code du système.

### Essais demandés

- Ce qui est écrit par SQLDOS est relu et contrôlé par `disque.c` (contrôle complet : chaînes, place libre, tailles, numéros, secteurs perdus ou en double), jamais seulement par SQLDOS.
- Une suite au hasard, reproductible, d'au moins 500 opérations (créer, agrandir, effacer, renommer, copier) sur deux disquettes, comparée à un modèle tenu par le programme d'essai ; contrôle complet à chaque pas.
- Coupure : arrêter la machine à chaque écriture de secteur d'une création, d'un effacement et d'un remplacement ; la disquette doit rester lisible et ses autres fichiers intacts.
- Disquettes pleine, protégée, à une face, en simple densité, répertoire plein, place libre abîmée, disquette changée entre deux commandes.
- Une disquette faite par FORMAT est comparée à celle de `disque.c`, puis reçoit le système par COPY et LINK, et démarre.
- Contre-épreuves pour chacun de ces points.

## 12. N:, lecteur du réseau [C]

- N: est le lecteur 3, que le moniteur ne connaît jamais. `NET` charge le pilote `NET.SYS` et remplace les adresses de DE00, DE03, DE09, DE0C, DE0F et DE12 ; pour les autres lecteurs, rien ne change. `NET OFF` et le démarrage remettent celles du système. Aucune place de la mémoire des programmes n'est prise.
- **Image** : suite de secteurs de 256 octets, autant dans chaque piste, piste 0 comprise, sans en-tête. Le secteur S de la piste P est au rang P x N + S - 1, N étant l'octet 39 du SIR.
- **Transport** : HTTP/1.1, `GET chemin` avec `Range: bytes=` et huit chiffres pour chaque borne ; seule la réponse 206 est acceptée. La connexion est gardée ; coupée, elle est refaite. Par la carte picowifi2ext, sans chiffrement.
- **Erreurs** : écrire, 11 ; serveur injoignable ou carte absente, 16 ; réponse fausse ou coupée, trois essais, puis 9. Silence : onze secondes par essai. En-têtes sans fin : abandon après 4096 octets.
- **Noms** : quand N: est branché, `N:` en tête d'un nom de fichier désigne ce lecteur ; sinon « : » reste le séparateur de commandes. `CAT N:` et `COPY N:,...` : le lecteur entier.
- `NET` refuse un autre système que celui pour lequel il est fait : « SQ » et un numéro en CCFD-CCFF.
