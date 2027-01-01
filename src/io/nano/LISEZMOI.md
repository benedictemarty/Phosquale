# Coupleur Nano-Réseau

Copie synchronisée du projet **NanoReseau** (`~/Projets/NanoReseau`), même auteur, EUPL-1.2.
Ne pas les modifier ici : corriger là-bas, puis recopier (même règle que `picowifi/`).

Deux piles, toutes deux en F0B0-F0BF (exclusives l'une de l'autre) :

- **Coupleur inventé** (`nano.c`/`nano.h`, transport `trame.c`/`hote.c`) : réseau propre au
  Squale, trames `[dst][src][type][long]` sur TCP. Branchement : `squale_plug_nano`,
  options `--nano` / `--nano-hote`.
- **Coupleur fidèle** (`hdlc`, `mc6854`, `bus`, `nrp`, `tete`, `busnet`, enveloppés par
  `nanofid.c`/`nanofid.h`) : reproduit le vrai Nanoréseau Thomson (MC6854, bus RS-485 en
  CSMA, HDLC, en-tête 3 octets, codes tâche réseau). Registres sur `a & 7` (0-3 = MC6854,
  4 = n° de station). Branchement : `squale_plug_nanofid`, option `--nano-fidele N`.
  `busnet` (répéteur TCP) permet de relier plusieurs émulateurs : `--nano-fidele-hote
  HOTE:PORT` (serveur `nanobus` côté NanoReseau). Voir
  `NanoReseau/docs/protocole-nanoreseau-thomson.md` et `NanoReseau/docs/mode-fidele.md`.

`nanofid.c`/`nanofid.h` sont propres à Phosquale (l'enveloppe de bus) ; tous les autres
fichiers viennent de NanoReseau. Le branchement (décodage du bus, instantané, options) est
dans `src/machine.c`, `src/main.c`, `src/config.c`, `src/storage/state.c`.
