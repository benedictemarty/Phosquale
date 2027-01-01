# Coupleur Nano-Réseau

Copie synchronisée du projet **NanoReseau** (`~/Projets/NanoReseau`), même auteur, EUPL-1.2.
Ne pas modifier les fichiers venus de NanoReseau ici : corriger là-bas, puis recopier (même
règle que `picowifi/`).

Le coupleur reproduit le vrai protocole Nanoréseau Thomson, en `$F0B0-$F0BF` :

- **Pile NanoReseau** (`hdlc`, `mc6854`, `bus`, `nrp`, `tete`, `busnet`) : contrôleur
  MC6854 (ADLC), bus RS-485 en CSMA, trames HDLC, protocole à en-tête 3 octets, codes tâche
  réseau, tête de réseau, transport de bus par TCP. Voir
  `NanoReseau/docs/protocole-nanoreseau-thomson.md` et `NanoReseau/docs/mode-fidele.md`.
- **Enveloppe Phosquale** (`nano.c`/`nano.h`, propre à cet émulateur) : expose le MC6854 +
  le numéro de station sur le bus du Squale (registres sur `a & 7` : 0-3 = MC6854, 4 = n° de
  station), avec un bus interne et une tête locale optionnelle, ou une liaison à un bus
  distant (`nano_relie`). Branchement : `squale_plug_nano`, options `--nano N` /
  `--nano-hote HOTE:PORT` (serveur `nanobus` côté NanoReseau).

Le branchement (décodage du bus, instantané, options) est dans `src/machine.c`,
`src/main.c`, `src/storage/state.c`.
