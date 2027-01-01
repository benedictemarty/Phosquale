# Plan agile

| Épopée | Contenu | État |
|---|---|---|
| E1 | Cœur : 6809, mémoire, PIA, banques de ROM | fait (0.1.0) |
| E2 | EF9365, clavier, manettes, son, cartouches | fait (0.1.0) ; son jamais comparé à une vraie machine |
| E3 | Validation avec le moniteur et MAME | commencé (0.1.0) : accueil et commande M identiques à MAME ; deux démos tournent |
| E4 | Cassette : ACIA 6850, modulation 1300/2100 Hz à 1200 bauds, commandes C, E et S, fichiers WAV | fait (0.2.0) : trois cassettes de démonstration chargées, aller-retour S, C et E ; aucune bande d'époque essayée |
| E5 | Débogueur : désassembleur 6809, points d'arrêt, trace, pilotage par texte | fait (0.3.0) |
| E6 | Disquettes : WD1770, FLEX | fait (0.4.2) : FLEX et Forth-83 démarrent, FLEX écrit un fichier ; aucune comparaison avec MAME ni une vraie machine |
| E7 | Modem EFB7510, imprimante, crayon lumineux | fait : imprimante (0.7.0), crayon (0.8.0), modem (0.9.0) essayé avec un serveur local seulement |
| E8 | Menu F1, configuration, instantanés | fait (0.5.0, 0.6.0) ; parcours de tous les dossiers (0.34.0) ; fenêtre à juger par une personne |
| E9 | Moniteur libre, écrit d'après une description | fait (0.10.0) : intégré, choix dans le menu F1 ; 64 colonnes (0.11.0), retirées (0.28.0) ; jamais essayé sur une vraie machine |
| E10 | SQLDOS (SQDOS jusqu'à la 0.39.0), DOS libre, compatible FLEX : 1. lire et lancer, 2. écrire et formater, 3. logiciels d'époque un par un | étapes 1 (0.12.0) et 2 (0.25.0) faites, place perdue récupérée (0.26.0), avec le moniteur libre et celui d'origine ; renommé et publié le 2026-12-31 (0.40.0, GitHub, Prophet) ; étape 3 faite (0.41.0), [liste](squale/logiciels.md), Dynastar réglé pour le Squale, effacements de SQLMON identiques à l'original (0.42.0, publiée le 2026-12-31 sur GitHub et Prophet), pilote d'imprimante et disquette « atelier » (0.43.0, publiée le 2026-12-31 sur GitHub et Prophet) ; jamais essayé sur une vraie machine |
| E11 | Invasion, jeu original sur cartouche : 1. version jouable, 2. réglages après essai par l'utilisateur | étape 1 faite (0.13.0) ; cassette et disquette (0.14.0) ; thème spatial et titre illustré, demandés par l'utilisateur (0.15.0) ; image du titre par Gemini (0.16.0) ; musique du titre (0.17.0) ; nom Invasion, réglage des touches, manette, meilleurs scores avec pseudo, crédits, demandés par l'utilisateur (0.18.0) ; démonstration, volume, touche des crédits (0.19.0) ; dessins en deux couleurs, soucoupe animée (0.21.0) ; quatre tableaux (0.23.0) ; deux joueurs, chacun son tour (0.24.0) |
| E12 | Manuel de développement avec exemples : 1. outils, premiers programmes, petit jeu ; 2. disquette, essais par des débutants | étape 1 faite (0.20.0) ; cartographie de la mémoire (0.21.1) ; outil cassette (0.22.0) |
| E13 | Version Windows : 1. exécutable, 2. paquet avec notices, 3. essai sur un vrai Windows | étapes 1 et 2 faites (0.27.0), essayées sous Wine seulement ; publiée le 2026-12-29 (GitHub, Prophet) |
| E14 | Bibliothèque de sprites pour les programmeurs : 1. tracé progressif dans l'émulateur, 2. bibliothèque et outil de conversion, 3. cartouche de démonstration, 4. essai sur un vrai Squale | étape 1 faite (0.30.0) ; étape 2 faite (0.31.0) ; étape 3 faite (0.32.0) |
| E15 | Poker, porté de Poker pour Neo6502 : 1. jeu complet en cartouche, cassette et disquette, 2. réglages après essai par l'utilisateur, 3. paquets et publication, 4. essai sur un vrai Squale | étape 1 faite (0.35.0) ; cartes redessinées après essai par l'utilisateur (0.35.1) ; suite dans le dépôt SqPoker (0.38.0) |
| E16 | Carte Wi-Fi picowifi2ext : 1. émulation par `--wifi`, 2. essai avec SQMINITEL, 3. comparaison avec la vraie carte quand elle existera | étape 1 faite (0.36.0), publiée (0.38.0) ; ligne du menu F1 (0.39.0), publiée le 2026-12-30 (GitHub, Prophet) |
| E17 | Caractères libres pour l'EF9365 : 1. les 96 dessins, le fichier de 480 octets, l'option, 2. retouches après essai par l'utilisateur | étape 1 faite (0.37.0) |
| E19 | N:, disque du réseau sous SQLDOS : 1. lire une image à travers la carte Wi-Fi, sur PC et dans le navigateur, 2. publier l'image de Prophet, 3. la même disquette par le menu F1, sans SQLDOS, et serveur local, 4. vraie carte, 5. écrire, à décider | étapes 1 et 2 faites (0.45.0), 3 faite (0.46.0) |
| E18 | Version pour navigateur (WebAssembly) | faite et essayée dans Chrome (0.44.0), allure de Phosphoric et de Phosphoneo (0.44.1), en ligne depuis le 2026-12-31 sur https://prophet.3617.fr/squale ; essayée aussi dans WebKitGTK (0.44.2) ; restent Firefox, Safari sur Mac et iPhone, et un vrai téléphone Android |

Une histoire est terminée quand ses tests passent (`make tests`, puis avec `SANITIZE=1`), et que la documentation et le journal sont à jour.
