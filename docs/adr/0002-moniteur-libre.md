# ADR 0002 : SQLMON, moniteur libre

- **Statut** : accepté, 2026-12-28
- **Contexte** : le SQMON V2R1 est diffusé avec l'accord de son auteur, mais n'est pas libre. Sans lui, l'émulateur ne lançait que des cartouches.
- **Décision** : réécrire le moniteur sous EUPL-1.2, en séparant deux rôles.
  1. La description (`rom/SPEC.md`, `rom/MATERIEL.md`) : ce que chaque fonction rend, d'après la documentation d'époque et des mesures. Son rédacteur connaissait le code
     de l'original ; elle ne contient ni code ni organisation interne de celui-ci.
  2. Le programme (`rom/moniteur.asm`, `rom/*.inc`) : écrit dans un dossier isolé, avec la description, l'émulateur et l'assembleur seulement. Les écarts trouvés ensuite ont été
     renvoyés sous forme de comportement attendu.
- **Contrôle** : les commandes lancées pendant l'écriture ont été relevées ; aucune n'ouvre l'original ni un fichier extérieur au dossier. `rom/JOURNAL.md` donne les fichiers lus et les choix faits.
- **Comparaison** : l'original n'est qu'exécuté, à côté, avec les mêmes appels (`tests/test_libre.sh`). `tests/test_rom_libre.c` ne s'appuie que sur la description.
- **Conséquences** : l'émulateur démarre sans fichier extérieur. La ROM pourra servir à une carte FPGA ou à une vraie machine, où elle n'a pas été essayée. Ceci décrit une méthode, pas un avis juridique.
