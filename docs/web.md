# Version pour navigateur

En ligne : https://prophet.3617.fr/squale

`make web` construit `build/web`, un dossier de fichiers statiques. `make run-web` le sert sur http://127.0.0.1:8090/, avec les disquettes de `disquettes/` pour N: et un relais vers le catalogue Prophet ; ouvrir `index.html` directement ne marche pas, le navigateur refuse alors de charger le programme.

| Fichier | Rôle |
|---|---|
| `web/web.c` | les fonctions du cœur appelées par la page ; le reste du cœur est celui des versions PC, sans changement |
| `web/page.js` | écran, clavier, manettes, son, fichiers |
| `web/son.js` | file d'attente du son, dans le fil audio du navigateur |
| `web/index.html`, `web/page.css` | la page |

- **Allure** : celle des pages de Phosphoric et de Phosphoneo (`play.css` de Prophet) : barre d'icônes, clavier posé sur l'écran, filtre CRT. Toute nouvelle fonction va dans la barre ou dans un volet.
- **Adresse** : `?p=invasion`, `sqldos`, `atelier` ou `moniteur` choisit le programme ; `?media=/chemin/fichier.imd` ouvre un fichier du même site.
- **Vitesse** : celle du Squale, une image toutes les 20 ms environ ; la lecture d'une cassette est accélérée. Page cachée : la machine s'arrête.
- **Clavier** : on tape un caractère, la page enfonce la touche du Squale qui le donne, quelle que soit la disposition du clavier. Elle déverrouille le clavier du Squale à la première touche.
- **Ctrl** : le navigateur garde Ctrl+N, Ctrl+T et Ctrl+W ; Alt sert de Ctrl, et le clavier à l'écran a une touche Ctrl.
- **Disquettes** : en mémoire seulement. Le bouton Enregistrer télécharge un `.imd` ; la page prévient avant de perdre des changements.
- **Imprimante** : toujours branchée, en texte.
- **Réseau** : la carte Wi-Fi est toujours branchée, pour le disque N: de SQLDOS. Un navigateur ne fait pas de TCP : `src/io/net.c` y remplace la connexion par `fetch`, vers le site de la page seulement, et ne comprend que GET. `NET` sans adresse demande `/files/n-squale/2` à ce site.
- **Absents** : modem, instantanés, débogueur, impression Epson.
- **Droits** : moniteur et caractères libres seulement, aucune ROM d'origine.
- **Hébergement** : tous les scripts sont dans des fichiers ; la règle `script-src 'self' 'wasm-unsafe-eval'` suffit. Servir `.wasm` en `application/wasm`. Le son demande HTTPS, ou 127.0.0.1.

`make test-web` (Chrome et Playwright) : écrans identiques à ceux de la version PC pour le moniteur, Invasion et SQLDOS ; vitesse ; pause ; texte tapé et relu sur la disquette ; atelier entier, de Dynastar à l'imprimante ; allure et volets ; page de 390 points de large. Le son n'est pas écouté par l'essai. La page est aussi essayée dans WebKitGTK 4.1, le moteur de Safari dans sa version Linux (`python3-gi`, `xvfb-run` ; sauté s'ils manquent). Safari lui-même, un iPhone, un vrai téléphone Android et Firefox n'ont pas été essayés.
