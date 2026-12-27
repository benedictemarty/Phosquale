# ADR 0001 : architecture de Phosquale

- **Statut** : accepté, 2026-12-27
- **Contexte** : MAME émule le Squale, mais note la cassette et l'ACIA comme restant à faire. Phosphector est lié au Z80 et à la vidéo des Hector.
- **Décision** : projet séparé, mêmes conventions (C11, Makefile seul, SDL2 facultatif, mode sans fenêtre). Cœur 6809 écrit pour ce projet,
  cadencé à l'instruction. L'unité de temps est le cycle du 6809 (875 kHz) ; EF9365 et AY avancent de deux périodes par cycle.
- **Sources** : le schéma KiCad fait foi pour le câblage ; MAME sert de comparaison, sans reprise de code.
- **Conséquence** : un accès au milieu d'une instruction voit les périphériques tels qu'au début de celle-ci.
