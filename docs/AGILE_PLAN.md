# Plan agile

| Épopée | Contenu | État |
|---|---|---|
| E1 | Cœur : 6809, mémoire, PIA, banques de ROM | fait (0.1.0) |
| E2 | EF9365, clavier, manettes, son, cartouches | fait (0.1.0) ; son jamais comparé à une vraie machine |
| E3 | Validation avec le moniteur et MAME | commencé (0.1.0) : accueil et commande M identiques à MAME ; deux démos tournent |
| E4 | Cassette : ACIA 6850, modulation 1300/2100 Hz à 1200 bauds, commandes C, E et S, fichiers WAV | fait (0.2.0) : trois cassettes de démonstration chargées, aller-retour S, C et E ; aucune bande d'époque essayée |
| E5 | Débogueur : désassembleur 6809, points d'arrêt, trace, pilotage par texte | fait (0.3.0) |
| E6 | Disquettes : WD1770, FLEX | à faire, prochaine étape ; voir « Pistes pour E6 » |
| E7 | Modem EFB7510, imprimante, crayon lumineux | à faire |
| E8 | Menu F1, configuration, instantanés | à faire |

Une histoire est terminée quand ses tests passent (`make tests`, puis avec `SANITIZE=1`), et que la documentation et le journal sont à jour.

## Pistes pour E6

Relevé le 2026-12-27 sur forum.system-cfg.com (sujets 16566 et « Emulation »), rien n'est encore vérifié ici.

- Carte contrôleur : WD1770 sur F080-F087, PIA 6821 sur F088-F08F, jusqu'à quatre lecteurs ; le signal de changement de disquette n'est pas relié.
- Au démarrage, le moniteur relirait F08A et le comparerait à $28 pour savoir si la carte est présente.
- Image connue : une disquette FLEX du Goupil avec un Forth-83 (39 pistes, 32 secteurs par piste d'après un membre du forum), format IMD.
  Le même membre dit que l'amorçage n'affiche que des « + ». Le FLEX du Squale serait dans la cartouche SBASIC.
