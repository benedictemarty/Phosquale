# Coupleur Nano-Réseau

Copie synchronisée de `nano.c` et `nano.h` du projet **NanoReseau** (`~/Projets/NanoReseau`),
version 0.1.0, même auteur, EUPL-1.2.

Ne pas les modifier ici : corriger là-bas, puis recopier (même règle que `picowifi/`).

Le coupleur répond sur le bus du Squale en F0B0-F0BF. Le branchement propre à Phosquale
(`squale_plug_nano`, décodage du bus, option `--nano`, instantané) est dans `src/machine.c`,
`src/main.c`, `src/config.c` et `src/storage/state.c`.
