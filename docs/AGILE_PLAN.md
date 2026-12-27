# Plan agile

| Épopée | Contenu | État |
|---|---|---|
| E1 | Cœur : 6809, mémoire, PIA, banques de ROM | fait (0.1.0) |
| E2 | EF9365, clavier, manettes, son, cartouches | fait (0.1.0) ; son jamais comparé à une vraie machine |
| E3 | Validation avec le moniteur et MAME | commencé (0.1.0) : accueil et commande M identiques à MAME ; deux démos tournent |
| E4 | Cassette : ACIA 6850, modulation 1300/2100 Hz à 1200 bauds, commandes C, E et S, fichiers WAV | fait (0.2.0) : trois cassettes de démonstration chargées, aller-retour S, C et E ; aucune bande d'époque essayée |
| E5 | Débogueur : désassembleur 6809, points d'arrêt, trace, pilotage par texte | fait (0.3.0) |
| E6 | Disquettes : WD1770, FLEX | contrôleur et images faits (0.4.0) ; reste à démarrer FLEX, faute de disquette |
| E7 | Modem EFB7510, imprimante, crayon lumineux | à faire |
| E8 | Menu F1, configuration, instantanés | à faire |

Une histoire est terminée quand ses tests passent (`make tests`, puis avec `SANITIZE=1`), et que la documentation et le journal sont à jour.
