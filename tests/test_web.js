/* SPDX-License-Identifier: EUPL-1.2 */
/* Version pour navigateur, dans Chrome, avec Playwright : test_web.js DOSSIER PHOSQUALE DISQUE TEMPORAIRE. Écrans comparés à ceux de la version
 * PC, puis une séance au clavier : écrire, enregistrer, compiler, imprimer. La page est servie avec des règles de sécurité strictes. */
'use strict';
const { chromium } = require('playwright'), http = require('http'), fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const [dossier, phosquale, disque, T] = process.argv.slice(2).map(p => path.resolve(p));
let rates = 0;
const verifie = (ok, quoi) => { if (!ok) { rates++; console.log('ÉCHEC web : ' + quoi); } };
const TYPES = { '.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css', '.wasm': 'application/wasm', '.svg': 'image/svg+xml', '.json': 'application/json' };
const serveur = http.createServer((q, r) => {
  const f = path.join(dossier, path.normalize(decodeURIComponent(q.url.split('?')[0])).replace(/\/$/, '/index.html'));
  if (!f.startsWith(dossier) || !fs.existsSync(f)) { r.writeHead(404); r.end(); return; }
  const plage = /^bytes=(\d+)-(\d+)$/.exec(q.headers.range || '');
  if (plage) { const d = fs.readFileSync(f).subarray(+plage[1], +plage[2] + 1); r.writeHead(d.length ? 206 : 416, { 'Content-Length': d.length }); r.end(d); return; }
  r.writeHead(200, { 'Content-Type': TYPES[path.extname(f)] || 'application/octet-stream',
    'Content-Security-Policy': "default-src 'self'; script-src 'self' 'wasm-unsafe-eval'; style-src 'self'; img-src 'self' data:; object-src 'none'; base-uri 'none'" });
  r.end(fs.readFileSync(f));
});
(async () => {
  fs.mkdirSync(T, { recursive: true });
  await new Promise(ok => serveur.listen(0, '127.0.0.1', ok));
  const base = 'http://127.0.0.1:' + serveur.address().port + '/', nav = await chromium.launch({ channel: process.env.CANAL || 'chrome' });
  const ouvre = async (suite, options) => {
    const p = await nav.newPage(options); p.setDefaultTimeout(8000);
    p.on('console', m => { if (m.type() === 'error') verifie(false, 'console : ' + m.text()); });
    p.on('pageerror', e => verifie(false, 'page : ' + e.message));
    await p.goto(base + suite); await p.waitForFunction(() => window.phosquale && !document.getElementById('depart').disabled, null, { timeout: 15000 });
    return p;
  };
  const avance = (p, n) => p.evaluate(n => window.phosquale.avance(n), n);
  const ecran = p => p.evaluate(() => Array.from(document.getElementById('ecran').getContext('2d').getImageData(0, 0, 256, 256).data));
  const pc = (nom, n, ...args) => {
    const f = path.join(T, nom + '.ppm');
    execFileSync(phosquale, ['-n', '--no-config', '--rom', 'libre', '--charset', 'libre', '-f', String(n), '--screenshot', f, ...args], { stdio: 'ignore' });
    return fs.readFileSync(f).subarray(-196608);
  };
  const s = n => path.join(dossier, 'supports', n);
  const compare = async (cle, n, ...args) => {
    const p = await ouvre('?p=' + cle); await avance(p, n);
    const a = await ecran(p), b = pc(cle, n, ...args); let d = 0;
    for (let i = 0; i < 65536; i++) d += a[i * 4] !== b[i * 3] || a[i * 4 + 1] !== b[i * 3 + 1] || a[i * 4 + 2] !== b[i * 3 + 2];
    verifie(!d, cle + ' : ' + d + ' points différents de la version PC');
    await p.close();
  };
  await Promise.all([compare('moniteur', 300), compare('invasion', 700, '--cart', s('invasion.rom')), compare('sqldos', 900, '--disk', s('sqldos.imd'), '--disk2', s('vierge.imd'))]);

  /* vitesse : en une seconde et demie, autant d'images que sur la machine, à 10 % près ; et du son */
  const p = await ouvre('?p=invasion');
  await p.click('#depart'); await p.waitForTimeout(500);
  const v = await p.evaluate(async () => { const a = window.phosquale.etat(), t = performance.now(); await new Promise(o => setTimeout(o, 1500)); return (window.phosquale.etat().images - a.images) * a.duree / (performance.now() - t); });
  verifie(v > 0.9 && v < 1.1, 'vitesse ' + v.toFixed(2) + ' au lieu de 1');
  await p.click('#pause'); const n0 = await p.evaluate(() => window.phosquale.etat().images); await p.waitForTimeout(200);
  verifie(n0 === await p.evaluate(() => window.phosquale.etat().images), 'la pause n\'arrête pas la machine');
  await p.close();

  /* SQLDOS : chiffres et signes, disquette du lecteur 1 enregistrée */
  const tape = async (p, texte, n) => { await p.keyboard.type(texte); await avance(p, texte.length * 8 + 40); await avance(p, n); };
  const volet = async (p, b) => { if (await p.getAttribute(b, 'aria-pressed') !== 'true') await p.click(b); };
  const recupere = async (p, l, nom) => {
    await volet(p, '#b-disques');
    const [d] = await Promise.all([p.waitForEvent('download'), p.click('.lecteur[data-lecteur="' + l + '"] button:nth-child(2)')]);
    await d.saveAs(path.join(T, nom)); return path.join(T, nom);
  };
  const extrait = (image, nom) => { const f = path.join(T, nom); fs.rmSync(f, { force: true }); try { execFileSync(disque, ['extraire', image, nom, f, '-t'], { stdio: 'ignore' }); return fs.readFileSync(f, 'latin1').replace(/\r/g, '').trim(); } catch { return '(absent)'; } };
  const seanceSqldos = async () => {
  const p = await ouvre('?p=sqldos'); await p.click('#depart'); await avance(p, 900);
  await tape(p, '\r', 300);
  await tape(p, 'BUILD 1.NOTE\r', 400); await tape(p, 'Chiffres 12345 (a+b)*c="ok" ; <fin>?\r', 100); await tape(p, '#\r', 500);
  verifie((await p.textContent('.lecteur[data-lecteur="1"]')).includes('modifiée'), 'disquette modifiée non signalée');
  verifie(extrait(await recupere(p, 1, 'note.imd'), 'NOTE.TXT') === 'Chiffres 12345 (a+b)*c="ok" ; <fin>?', 'texte tapé : ' + extrait(path.join(T, 'note.imd'), 'NOTE.TXT'));
  /* clavier à l'écran : CAT, puis une disquette déposée par l'utilisateur */
  verifie(!await p.isVisible('#clavier'), 'le clavier à l\'écran cache ce qu\'on tape'); await p.click('#montre-clavier');
  for (const t of ['C', 'A', 'T', 'Espace', '1', 'Ret']) { await p.locator('#clavier button', { hasText: new RegExp(t.length > 1 ? t : '^\\S?\\s*' + t + '$') }).first().click(); await avance(p, 12); }
  await avance(p, 500);
  await p.screenshot({ path: path.join(T, 'sqldos.png'), fullPage: true });
  await p.close();
  };

  const seanceAtelier = async () => {
  if (fs.existsSync(s('atelier.imd'))) {
    const p = await ouvre('?p=atelier'); await p.click('#depart'); await avance(p, 900); await tape(p, '\r', 400);
    await tape(p, 'DS ESSAI.TXT\r', 4000);
    await tape(p, "program essai;\rbegin writeln('ECRIT DANS LE NAVIGATEUR') end.\r", 700);
    await p.screenshot({ path: path.join(T, 'dynastar.png') });
    await p.keyboard.press('Alt+n'); await avance(p, 900); await tape(p, 'X', 3500);
    await tape(p, 'PASCAL ESSAI.TXT ESSAI\r', 4000); await tape(p, 'RUN ESSAI >P\r', 1500); await tape(p, 'DF LETTRE.TXT\r', 5000);
    const papier = await p.textContent('#papier');
    verifie(/ECRIT DANS LE NAVIGATEUR[^]*CHERS AMIS,/.test(papier), 'papier : ' + papier.slice(0, 200));
    verifie(extrait(await recupere(p, 0, 'atelier.imd'), 'ESSAI.TXT').includes('NAVIGATEUR'), 'texte de Dynastar non enregistré');
    await p.screenshot({ path: path.join(T, 'atelier.png'), fullPage: true });
    await p.close();
  } else console.log('web : disquette atelier absente, sa séance est sautée');
  };

  const telephone = async () => {
  const p = await ouvre('?media=/supports/sqldos.imd', { viewport: { width: 390, height: 800 } }); await avance(p, 900);
  verifie((await p.textContent('.lecteur[data-lecteur="0"]')).includes('sqldos.imd'), '?media= : disquette absente');
  verifie(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), 'la page déborde sur un téléphone');
  verifie(await p.isVisible('#clavier'), 'clavier absent sur un téléphone');
  const d = await p.locator('#depart').boundingBox(), l = await p.locator('#clavier').boundingBox(); verifie(d.y + d.height < l.y, 'Démarrer sur le clavier');
  verifie(await p.evaluate(() => document.getElementById('clavier').getBoundingClientRect().top >= document.getElementById('ecran').getBoundingClientRect().bottom), 'clavier sur l\'écran d\'un téléphone');
  await p.screenshot({ path: path.join(T, 'telephone.png'), fullPage: true });
  };
  /* N: : la carte Wi-Fi de la page, qui ne joint que le site de la page */
  const lecteurN = async () => {
  const f = path.join(T, 'n.imd'), brut = path.join(dossier, 'supports', 'n.dsk'); fs.writeFileSync(path.join(T, 'n.txt'), 'VENU DU SITE\n');
  for (const a of [['creer', f, '-n', 'SURLESITE', '-p', '5'], ['ajouter', f, '-t', path.join(T, 'n.txt'), 'NOUVELLE.TXT'], ['brut', f, brut]]) execFileSync(disque, a, { stdio: 'ignore' });
  const p = await ouvre('?p=sqldos'); await p.click('#depart'); await avance(p, 900); await tape(p, '\r', 400);
  const attend = async (nom, texte) => { for (let i = 0; i < 80; i++) { await p.waitForTimeout(100); await avance(p, 20); const t = extrait(await enregistre1(nom), 'COPIE.TXT'); if (t === texte) return true; } return false; };
  const enregistre1 = async nom => { const o = await p.evaluate(() => { const P = window.phosquale; P.M.ccall('web_enregistre', 'number', ['number', 'string'], [1, '/k/v.imd']); return Array.from(P.M.FS.readFile('/k/v.imd')); }); fs.writeFileSync(path.join(T, nom), Buffer.from(o)); return path.join(T, nom); };
  await tape(p, 'NET 127.0.0.1:' + serveur.address().port + '/supports/n.dsk\r', 200); await p.waitForTimeout(2500);
  await tape(p, 'COPY N:NOUVELLE.TXT,1.COPIE.TXT\r', 200);
  verifie(await attend('n1.imd', 'VENU DU SITE'), 'N: : fichier du site non copié');
  /* NET sans adresse : le catalogue, demandé au site de la page */
  const image = fs.readFileSync(brut); let vues = 0;
  await p.route('**/files/n-squale/2', r => { const g = /^bytes=(\d+)-(\d+)$/.exec(r.request().headers().range || ''); vues++; r.fulfill({ status: g ? 206 : 400, body: g ? image.subarray(+g[1], +g[2] + 1) : '' }); });
  await tape(p, 'NET OFF\r', 200); await p.waitForTimeout(500); await tape(p, 'NET\r', 200); await p.waitForTimeout(2500); await tape(p, 'COPY N:NOUVELLE.TXT,1.COPIE2.TXT\r', 200);
  let copie = false; for (let i = 0; i < 80 && !copie; i++) { await p.waitForTimeout(100); await avance(p, 20); copie = extrait(await enregistre1('n2.imd'), 'COPIE2.TXT') === 'VENU DU SITE'; }
  verifie(copie && vues > 3, 'N: : catalogue non lu, ' + vues + ' demandes');
  await tape(p, 'NET example.org/supports/n.dsk\r', 300); await p.waitForTimeout(500); await p.screenshot({ path: path.join(T, 'n.png') });
  await p.close(); fs.rmSync(brut);
  };

  /* même allure que Phosphoric et Phosphoneo : barre à gauche, clavier posé sur l'écran, volet, filtre CRT */
  const allure = async () => {
  const p = await ouvre('?p=invasion', { viewport: { width: 1280, height: 720 } }); await avance(p, 700);
  const boite = q => p.locator(q).boundingBox();
  const r = await boite('#rail'), e = await boite('#ecran');
  verifie(r.x === 0 && r.width === 72 && e.x > 72 && e.y + e.height < 720 && Math.abs(e.width / e.height - 4 / 3) < 0.01, 'barre ou écran mal placés');
  verifie(!await p.isVisible('#clavier') && !await p.isVisible('#volet') && !await p.isVisible('#retour'), 'Invasion : clavier, volet ou retour montré');
  await p.click('#montre-clavier'); const c = await boite('#clavier');
  verifie(c.y > e.y && c.y + c.height <= e.y + e.height + 1, 'clavier pas posé sur l\'écran');
  await p.click('#crt'); verifie(await p.evaluate(() => document.getElementById('cadre').classList.contains('crt')), 'filtre CRT');
  for (const n of ['programmes', 'disques', 'papier', 'son', 'aide']) { await p.click('#b-' + n); verifie(await p.locator('#volet section:visible').count() === 1, 'volet ' + n); }
  const v = await boite('#volet'), k = await boite('#cadre'); verifie(v.x + v.width <= k.x, 'le volet couvre l\'écran');
  await p.click('#b-programmes'); await p.screenshot({ path: path.join(T, 'allure.png') });
  await p.click('#programmes [data-cle="sqldos"]'); await p.waitForFunction(() => window.phosquale.etat().actuel === 'sqldos');
  verifie(!await p.isVisible('#volet') && !await p.isVisible('#depart'), 'choisir un programme doit fermer le volet et démarrer');
  await avance(p, 900); await p.screenshot({ path: path.join(T, 'allure2.png') });
  await p.click('#montre-clavier'); await p.click('#montre-clavier'); await p.keyboard.press('A'); verifie(await p.isVisible('#clavier'), 'clavier demandé, puis caché en tapant');
  await p.close();
  };
  await Promise.all([seanceSqldos(), seanceAtelier(), telephone(), allure(), lecteurN()]);
  await nav.close(); serveur.close();
  console.log(rates ? 'web : ' + rates + ' échec(s)' : 'web : OK');
  process.exit(rates ? 1 : 0);
})().catch(e => { console.log('ÉCHEC web : ' + e.stack); process.exit(1); });
