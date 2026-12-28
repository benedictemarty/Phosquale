# Matériel, pour qui programme la ROM

Tiré du schéma et des notices. L'émulateur Phosquale, fourni avec ses sources (`src/`, `include/`), sert de référence pour le détail.

- **6809** à 875 000 cycles par seconde.
- **EF9365** en $F000-$F00F : état et commande, CTRL1, CTRL2, CSIZE, -, DELTAX, -, DELTAY, X fort, X faible, Y fort, Y faible, XLP, YLP. Bit 2 de l'état : prêt ; à attendre avant toute commande ou modification de registre. 256 x 256, Y vers le haut.
  Couleur prise dans REG1 pendant tout le tracé : ne pas la changer avant la fin. CTRL1 : bit 0 plume baissée, bit 1 plume (et non gomme), bit 3 écran cyclique ; `$0B` après l'initialisation. CTRL2 : bits 1-0 type de trait, bit 2 caractères penchés, bit 3 verticaux. Garder les interruptions de la puce coupées.
  Commandes : 4 efface l'écran, 5 X et Y à 0, 6 les deux, 7 (utile) efface l'écran et remet les registres à zéro, $0C **remplit l'écran** de la couleur, $0A pavé 5 x 8, $0B pavé 4 x 4, $10-$17 vecteurs, $18-$1F et $80-$FF vecteurs particuliers et courts, $20-$7F
  caractères, $0F lecture d'un point. Vérifier leur effet exact dans `src/video/ef9365.c`. Une commande longue prend jusqu'à une image (20 ms) : l'effacement en prend une ou deux.
- **Lecture de points** : placer X et Y, commande $0F, attendre, puis lire quatre points : $F020 et $F030, voir `src/machine.c` pour l'ordre.
- **REG1**, $F010, écriture seule : bits 3-0 couleur (I, R, V, B actifs à 0), 4 horloge d'émission de l'ACIA (1 : 1 200 bauds, 0 : 75), 5 prise de ligne, 6 voyant Lock (0 allumé), 7 banque de ROM.
- **PIA U75**, $F044-$F047 (données ou direction A, commande A, données ou direction B, commande B) : clavier. PA sort les lignes, une seule à 0 à la fois, PB lit les rangées, actives à 0 ; détail dans `src/io/keyboard.c`. CB2 (commande B) : au niveau haut, remet à zéro le compteur de la cartouche ; le laisser bas.
- **PIA U72**, $F048-$F04B. Port A : octet de la cartouche ; CA2 en impulsion à chaque lecture (commande $2C) avance le compteur de 16 bits. Port B : données de l'imprimante ; CB2 est la validation, active à 0, une impulsion brève ;
  l'acquittement arrive sur CB1, front montant, et lève le bit 7 de la commande B, effacé en lisant le port B. Imprimante prête : acquittement reçu, ou aucun octet envoyé depuis l'initialisation.
- $F04C-$F04F : ne jamais lire.
- **ACIA 6850**, $F050-$F051. Réception toujours à 19 200 Hz / 16. Le bit DCD se verrouille : lire l'état puis la donnée pour l'effacer. IRQ non reliée.
- **AY-3-8910**, $F060 numéro du registre, $F061 donnée, à 1,75 MHz (période = 1 750 000 / 16 / f). Port A (registre 14) : bits 3-0 manette 1, bit 5 interrupteur du crayon, 6 sonnerie, 7 bouton 1. Port B (15) : bits 3-0 manette 2, 4 Lock, 5 Shift, 6 Ctrl, 7 bouton 2 ; tout est actif à 0. Les ports sont des entrées : bits 7-6 du registre 7 à 0.
- **Carte de disquettes**, en option : WD1770 en $F080-$F083, PIA en $F088-$F08B. Port B du PIA (données $F08A, commande $F08B) : bits 3-0 choix du lecteur 0 à 3 (un seul à 1), bit 4 face, bit 5 simple densité. Voir `src/io/wd1770.c` et `src/machine.c`.
  DRQ et INTRQ ne sont pas reliés : scruter l'état. En double densité, un octet arrive toutes les 28 cycles : boucle serrée, interruptions masquées.
- **Crayon** : commande $08 (écran blanc) ou $09 ; la mesure se fait pendant l'image suivante ; bit 0 de l'état à 0 pendant l'attente, à 1 quand elle est finie ; bit 0 de XLP à 1 si le crayon a vu quelque chose ; colonne dans XLP bits 7-2, en unités de 4 points avec un cycle de retard à retrancher, ligne dans YLP. Voir `src/video/ef9365.c`.
- Cassette et modem partagent l'ACIA ; aucun moteur de magnétophone.
