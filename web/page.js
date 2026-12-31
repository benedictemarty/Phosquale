/* SPDX-License-Identifier: EUPL-1.2 */
/* La page : écran, son, clavier, manettes et fichiers. La machine est dans coeur.js, fait depuis web/web.c. */
'use strict';
(() => {
const $ = id => document.getElementById(id);
const SHIFT = 0x20, CTRL = 0x40, TIR = 0x80, HAUT = 8, BAS = 4, GAUCHE = 2, DROITE = 1;
const ecran = $('ecran'), dessin = ecran.getContext('2d', { alpha: false }), trame = dessin.createImageData(256, 256);
let M, F, duree = 20, marche = false, pause = false, retard = 0, avant = 0, images = 0, actuel = null, feuille = 0;

/* ---------- programmes ---------- */
const PROGRAMMES = {
  invasion: { nom: 'Invasion', cartouche: 'invasion.rom', aide: ['<b>←</b> <b>→</b> déplacent, <b>espace</b> tire.', '<b>1</b> ou <b>2</b> : nombre de joueurs. <b>R</b> : réglages. <b>Échap</b> : retour.', 'La manette et le pavé numérique marchent aussi.'] },
  sqldos: { nom: 'SQLDOS', disques: ['sqldos.imd', 'vierge.imd'], aide: ['À la date, taper <b>Entrée</b>.', '<code>CAT</code> liste la disquette, <code>LIST LISEZMOI</code> montre l\'aide.', 'Le lecteur 1 a une disquette vide, prête à servir : <code>CAT 1</code>.'] },
  atelier: { nom: 'Atelier', disques: ['atelier.imd'], aide: ['À la date, taper <b>Entrée</b>, puis <code>LIST ATELIER</code>.', 'Écrire : <code>DS ESSAI.TXT</code>, attendre la règle <code>!----!</code>. <b>Alt+N</b> puis <b>X</b> enregistre et quitte.', 'Programmer : <code>PASCAL BONJOUR.TXT BONJOUR</code>, puis <code>RUN BONJOUR</code>.', 'Imprimer : <code>DF LETTRE.TXT</code>. La feuille est dans <b>PAPIER</b>, à gauche.'] },
  dynastar: { fiche: 'dynastar.imd', nom: 'Dynastar', aide: ['À la date, taper <b>Entrée</b>, puis <code>LIST DYNASTAR</code> pour l\'aide.', '<code>DS LETTRE.TXT</code> ouvre un texte ; attendre la règle <code>!----!</code>.', '<b>Alt+N</b> puis <b>X</b> enregistre et quitte.'] },
  moniteur: { nom: 'Moniteur', aide: ['SQLMON, le moniteur libre, attend une lettre : <b>M</b>C000 montre la mémoire (Échap en sort), <b>D</b> démarre la disquette, <b>E</b> charge et lance une cassette, <b>R</b> redémarre.', 'Pour vos propres cartouches, disquettes et cassettes.'] }
};

function dit(texte, erreur) { $('message').textContent = texte; $('message').classList.toggle('erreur', !!erreur); }
const appel = (nom, rend, types, args) => M.ccall(nom, rend, types || [], args || []);
const message = () => appel('web_message', 'string').replace(/\/(d0|d1|k)\//, '');
const garde = nom => nom.replace(/[^\w.\- ]/g, '_').slice(-80) || 'fichier';
function pose(dossier, nom, octets) { const p = '/' + dossier + '/' + garde(nom); F.writeFile(p, octets); return p; }

async function telecharge(url) {
  const r = await fetch(url);
  if (!r.ok) throw new Error('fichier introuvable : ' + url);
  return new Uint8Array(await r.arrayBuffer());
}

/* Ce qui serait perdu est signalé une fois ; le second clic l'accepte */
let averti = '';
function perte(quoi, lecteurs) {
  if (averti === quoi || !lecteurs.some(l => M._web_etat(l) === 2)) { averti = ''; return false; }
  averti = quoi;
  dit('Disquette modifiée et pas enregistrée : l\'enregistrer, ou refaire le même geste pour abandonner les changements.', true);
  return true;
}

async function lance(cle) {
  const p = PROGRAMMES[cle];
  if (perte('lance ' + cle, [0, 1])) return;
  try {
    dit('Chargement…');
    const f = await Promise.all([p.cartouche, ...(p.disques || [])].map(n => n && telecharge('supports/' + n)));
    M._web_vide();
    if (p.cartouche) appel('web_ouvre', 'number', ['string'], [pose('k', p.cartouche, f[0])]);
    (p.disques || []).forEach((n, i) => appel('web_disquette', 'number', ['number', 'string'], [i, pose('d' + i, n, f[i + 1])]));
    relance(); choisi(cle); dit('');
    if (marche) ecran.focus();
  } catch (e) { dit('Chargement impossible, ' + e.message, true); }
}

function choisi(cle) {
  actuel = cle;
  for (const b of $('programmes').children) b.setAttribute('aria-pressed', b.dataset.cle === cle);
  const p = PROGRAMMES[cle] || { nom: 'Votre fichier', aide: ['Une disquette dans le lecteur 0 ou une cartouche démarre seule.', 'Cassette : <b>E</b> à l\'invite <code>*</code> du moniteur.'] };
  $('aide').innerHTML = '<h2>' + p.nom + '</h2>' + p.aide.map(l => '<p>' + l + '</p>').join('');     /* textes d'ici seulement */
  if (!choixClavier) montreClavier(cle !== 'invasion' || petit());          /* le vaisseau est en bas de l'écran */
  lecteurs();
}

/* ---------- volet et clavier : boutons de la barre ---------- */
let choixClavier = false;
const petit = () => matchMedia('(max-width: 720px)').matches;
function montreClavier(v) { $('clavier').hidden = !v; $('montre-clavier').setAttribute('aria-pressed', v); }
function volet(nom) {
  $('volet').hidden = !nom;
  for (const s of document.querySelectorAll('#volet section')) s.hidden = s.dataset.nom !== nom;
  for (const b of document.querySelectorAll('[data-volet]')) b.setAttribute('aria-pressed', b.dataset.volet === nom);
  if (nom === 'imprimante') $('b-papier').classList.remove('badge');
  if (!nom) ecran.focus();
}

function relance() { file.length = 0; tenues.clear(); essais = 0; attente = 0; M._web_mods(0); for (let t = 0; t < 128; t++) M._web_touche(t, 0); M._web_relance(); }

/* ---------- fichiers de l'utilisateur ---------- */
let vers = -1;
function demande(lecteur) { vers = lecteur; const f = $('fichier'); f.accept = lecteur < 0 ? '.imd,.dsk,.rom,.bin,.wav' : '.imd,.dsk'; f.value = ''; f.click(); }

function ouvre(nom, octets, lecteur) {
  const disque = /\.(imd|dsk)$/i.test(nom);
  if (disque) {
    if (lecteur < 0) lecteur = 0;
    if (perte('ouvre ' + lecteur + nom, [lecteur])) return;
    const vide = !M._web_etat(0);
    const ok = appel('web_disquette', 'number', ['number', 'string'], [lecteur, pose('d' + lecteur, nom, octets)]);
    dit(ok ? nom + ' est dans le lecteur ' + lecteur + (lecteur || vide ? '.' : '. Redémarrer pour lancer cette disquette.') : message(), !ok);
    if (ok && !lecteur && vide) { relance(); choisi(null); }
    lecteurs();
  } else {
    if (octets.length > 64 << 20) { dit('Fichier trop gros.', true); return; }
    const ok = appel('web_ouvre', 'number', ['string'], [pose('k', nom, octets)]);
    dit(message(), !ok);
    if (ok) choisi(null);
  }
  ecran.focus();
}

function enregistre(nom, octets, type) {
  const a = document.createElement('a');
  a.href = URL.createObjectURL(new Blob([octets], { type: type || 'application/octet-stream' })); a.download = nom;
  document.body.append(a); a.click(); a.remove();
  setTimeout(() => URL.revokeObjectURL(a.href), 60000);
}

const noms = ['', ''];
function nomDisque(l) { const d = F.readdir('/d' + l).filter(n => /\.(imd|dsk)$/i.test(n)); return d.length ? d.sort((a, b) => F.stat('/d' + l + '/' + b).mtime - F.stat('/d' + l + '/' + a).mtime)[0] : ''; }
function bouton(texte, action) { const b = document.createElement('button'); b.type = 'button'; b.textContent = texte; b.onclick = action; return b; }
const vus = [-1, -1];
function lecteurs(suivi) {
  if (!M) return;
  for (const boite of document.querySelectorAll('.lecteur')) {
    const l = +boite.dataset.lecteur, etat = M._web_etat(l);
    if (suivi && etat === vus[l]) continue;
    vus[l] = etat;
    if (etat) noms[l] = noms[l] && F.analyzePath('/d' + l + '/' + noms[l]).exists && suivi ? noms[l] : nomDisque(l);
    const titre = document.createElement('span'), rang = document.createElement('div');
    titre.textContent = 'Lecteur ' + l + ' : ' + (etat ? noms[l] + (etat === 2 ? ' (modifiée, à enregistrer)' : '') : 'vide');
    rang.append(bouton('Ouvrir', () => demande(l)));
    if (etat) rang.append(bouton('Enregistrer', () => {
      const p = '/k/sortie.imd';
      if (!appel('web_enregistre', 'number', ['number', 'string'], [l, p])) { dit('Enregistrement impossible.', true); return; }
      enregistre(noms[l].replace(/\.\w+$/, '') + '.imd', F.readFile(p)); F.unlink(p); lecteurs();
    }), bouton('Éjecter', () => { if (!perte('ejecte' + l, [l])) { appel('web_disquette', 'number', ['number', 'string'], [l, '']); lecteurs(); ecran.focus(); } }));
    boite.replaceChildren(titre, rang);
    $('voyant' + l).className = ['', 'plein', 'modifie'][etat]; $('voyant' + l).title = titre.textContent;
    $('b-disques').classList.toggle('badge', [0, 1].some(i => M._web_etat(i) === 2));
  }
}

function papier() {
  let n = 0;
  try { n = F.stat('/papier.txt').size; } catch { return; }
  if (n === feuille) return;
  feuille = n;
  $('b-papier').classList.toggle('badge', !!n && $('b-papier').getAttribute('aria-pressed') !== 'true');
  const p = $('papier'), t = F.readFile('/papier.txt', { encoding: 'binary' });
  p.textContent = Array.from(t.subarray(Math.max(0, t.length - 100000)), c => c === 12 ? '\n' : String.fromCharCode(c)).join('').replace(/\n{4,}/g, '\n\n\n');
  p.scrollTop = p.scrollHeight;
  $('papier-vide').hidden = !!n; $('papier-boutons').hidden = !n;
}

/* ---------- clavier : on tape un caractère, la touche du Squale qui le donne s'enfonce ---------- */
const SPECIALES = { Escape: 0x21, Enter: 0x27, NumpadEnter: 0x27, Backspace: 0x16, Delete: 0x16, ArrowUp: 0x07, ArrowLeft: 0x57, ArrowRight: 0x67, ArrowDown: 0x77 };
const PAVE = { Numpad8: HAUT, Numpad2: BAS, Numpad4: GAUCHE, Numpad6: DROITE, Numpad0: TIR };
const lachee = new Array(128).fill(-9), file = [], tenues = new Map();          /* tenues : origine -> { t, mods, depuis } */
let physique = 0, attente = 0, essais = 0, pave = 0, collant = 0;

function mods() {
  let v = physique;
  for (const k of tenues.values()) if (k.mods !== null) v = k.mods;
  M._web_mods(v);
}
/* Appelé avant chaque image. Une touche reste enfoncée, puis relâchée, trois images au moins ; Shift déverrouille d'abord le clavier. */
function clavier() {
  if (attente && attente-- > 1) return;
  while (file.length) {
    const e = file[0], k = tenues.get(e.origine);
    if (e.type === 'mods') { M._web_mods(e.v); file.shift(); attente = 5; return; }
    if (!e.bas) {
      if (k && images - k.depuis < 3) return;
      if (k) { tenues.delete(e.origine); if (![...tenues.values()].some(a => a.t === k.t)) { M._web_touche(k.t, 0); lachee[k.t] = images; } mods(); }
      file.shift();
      continue;
    }
    if (essais < 2 && M._web_verrou()) { essais++; file.unshift({ type: 'mods', v: SHIFT }, { type: 'mods', v: 0 }); continue; }
    /* une touche qui demande un autre Shift ou Ctrl : relâcher les précédentes */
    const gene = [...tenues].filter(([, a]) => a.mods !== null && e.mods !== null && a.mods !== e.mods);
    if (gene.length) {
      if (gene.some(([, a]) => images - a.depuis < 3)) return;
      for (const [o, a] of gene) { tenues.delete(o); M._web_touche(a.t, 0); lachee[a.t] = images; }
      mods(); attente = 3; return;
    }
    if (images - lachee[e.t] < 3) return;                    /* même touche deux fois de suite : la laisser remonter */
    tenues.set(e.origine, { t: e.t, mods: e.mods, depuis: images });
    M._web_touche(e.t, 1); mods(); file.shift();
  }
}
function enfonce(origine, t, m) { file.push({ bas: true, origine, t, mods: m }); }
function relache(origine) { file.push({ bas: false, origine }); }
function caractere(c, ctrl) {
  const t = M._web_cherche((ctrl ? c.toLowerCase() : c).charCodeAt(0));
  return t < 0 ? null : { t: t & 0x7F, m: (t & 256 ? SHIFT : 0) | (ctrl ? CTRL : 0) };
}
function lacheTout() { for (const o of tenues.keys()) relache(o); physique = pave = 0; if (M) { M._web_manette(0, 0); M._web_crayon(-1, -1); } decolle(); }

const occupe = e => marche && !pause && !e.target.closest('input, pre') && !(e.target.closest('button, a') && /^(Enter| |Tab)$/.test(e.key));
document.addEventListener('keydown', e => {
  if (!occupe(e) || e.metaKey || /^(F\d+|Tab)$/.test(e.key)) return;
  const alt = e.getModifierState('AltGraph');
  if (e.key === 'Shift') { physique |= SHIFT; if (!tenues.size) mods(); return; }
  if (e.key === 'Control' || e.key === 'Alt' || e.key === 'AltGraph') { if (e.key === 'Alt') e.preventDefault(); return; }
  if (PAVE[e.code]) { pave |= PAVE[e.code]; e.preventDefault(); return; }
  const ctrl = !alt && (e.ctrlKey || e.altKey) || !!(collant & CTRL);
  let k = null;
  if (SPECIALES[e.key] !== undefined) k = { t: SPECIALES[e.key], m: physique | (ctrl ? CTRL : 0) };
  else if (e.key.length === 1 || e.altKey) {
    let c = e.key;
    if (ctrl && !/^[a-z]$/i.test(c) && /^Key/.test(e.code)) c = e.code[3];      /* Alt+lettre donne un signe sur Mac */
    if (c.length === 1) k = caractere(c, ctrl);
  }
  if (!k) return;
  e.preventDefault();
  if (e.repeat) return;
  if (!choixClavier && !petit()) montreClavier(false);      /* un vrai clavier sert : ne pas cacher la ligne tapée */
  enfonce(e.code, k.t, k.m); decolle();
});
document.addEventListener('keyup', e => {
  if (!M) return;
  if (e.key === 'Shift') { physique &= ~SHIFT; if (!tenues.size) mods(); }
  if (PAVE[e.code]) pave &= ~PAVE[e.code];
  relache(e.code);
});
addEventListener('blur', lacheTout);

/* Clavier à l'écran. Shift et Ctrl restent pour la touche suivante, celle du vrai clavier comprise. */
const RANGS = ['1234567890:-', 'azertyuiop', 'qsdfghjklm', 'wxcvbn,;./'];
function decolle() { if (collant) { collant = 0; for (const b of document.querySelectorAll('#clavier [aria-pressed]')) b.setAttribute('aria-pressed', 'false'); } }
function faitClavier() {
  const boite = $('clavier');
  const touche = (texte, t, classe) => {
    const b = document.createElement('button'); b.type = 'button'; b.tabIndex = -1; b.className = classe || '';
    if (texte.length === 1) {
      const haut = Array.from({ length: 95 }, (_, i) => String.fromCharCode(32 + i)).find(c => M._web_cherche(c.charCodeAt(0)) === (t | 256));
      const s = document.createElement('small'); s.textContent = haut && !/[A-Z]/.test(haut) ? haut : '\u00a0'; b.append(s);
    }
    b.append(document.createElement('span')); b.lastChild.textContent = texte.length === 1 ? texte.toUpperCase() : texte;
    b.onpointerdown = e => { e.preventDefault(); if (!marche) return; b.setPointerCapture(e.pointerId); b.classList.add('tenue'); enfonce('ecran' + t, t, collant); decolle(); };
    b.onpointerup = b.onpointercancel = () => { b.classList.remove('tenue'); relache('ecran' + t); };
    b.oncontextmenu = e => e.preventDefault();
    return b;
  };
  const colle = (texte, bit) => { const b = document.createElement('button'); b.type = 'button'; b.tabIndex = -1; b.className = 'large'; b.textContent = texte; b.setAttribute('aria-pressed', 'false');
    b.onpointerdown = e => { e.preventDefault(); collant ^= bit; b.setAttribute('aria-pressed', !!(collant & bit)); }; return b; };
  const rangs = RANGS.map(r => { const d = document.createElement('div'); d.append(...Array.from(r, c => touche(c, M._web_cherche(c.charCodeAt(0)) & 0x7F))); return d; });
  rangs[0].prepend(touche('Échap', 0x21, 'large'));
  rangs[1].append(touche('Suppr', 0x16, 'large'));
  rangs[2].append(touche('Ret', 0x27, 'large'));
  const bas = document.createElement('div');
  bas.append(colle('Shift', SHIFT), colle('Ctrl', CTRL), touche('Espace', 0x44, 'espace'), touche('←', 0x57), touche('↑', 0x07), touche('↓', 0x77), touche('→', 0x67));
  boite.append(...rangs, bas);
}

/* ---------- manettes, crayon ---------- */
const joue = [0, 0];
function manettes() {
  const g = navigator.getGamepads ? [...navigator.getGamepads()].filter(p => p && p.connected).slice(0, 2) : [];
  for (let i = 0; i < 2; i++) {
    let v = i ? 0 : pave;
    const p = g[i];
    if (p) {
      const a = p.axes, b = n => p.buttons[n] && p.buttons[n].pressed;
      if (a[0] < -0.4 || b(14)) v |= GAUCHE;
      if (a[0] > 0.4 || b(15)) v |= DROITE;
      if (a[1] < -0.4 || b(12)) v |= HAUT;
      if (a[1] > 0.4 || b(13)) v |= BAS;
      if (b(0) || b(1) || b(2) || b(3)) v |= TIR;
    }
    if (v !== joue[i]) { joue[i] = v; M._web_manette(i, v); }
  }
}
function crayon(e) {
  if (!marche) return;
  const r = ecran.getBoundingClientRect(), leve = e.type === 'pointerup' || e.type === 'pointercancel' || !(e.buttons & 1);
  M._web_crayon(leve ? -1 : Math.floor((e.clientX - r.left) * 256 / r.width), leve ? -1 : Math.floor((e.clientY - r.top) * 256 / r.height));
}
for (const t of ['pointerdown', 'pointermove', 'pointerup', 'pointercancel']) ecran.addEventListener(t, crayon);

/* ---------- son ---------- */
let son = null, noeud = null, gain = null;
async function ouvreSon() {
  if (son) { son.resume(); return; }
  try { if (navigator.audioSession) navigator.audioSession.type = 'playback'; } catch { /* iPhone : sans cela, l'interrupteur silencieux coupe le son */ }
  try {
    son = new AudioContext({ sampleRate: 44100 });
    await son.audioWorklet.addModule('son.js');
    noeud = new AudioWorkletNode(son, 'son', { numberOfInputs: 0, outputChannelCount: [1] });
    gain = son.createGain(); volume(); noeud.connect(gain).connect(son.destination);
  } catch { noeud = null; dit('Son indisponible dans ce navigateur.', true); }
}
/* Safari coupe le son après un appel ou un passage par une autre application : le geste suivant le relance */
for (const t of ['pointerup', 'keydown']) addEventListener(t, () => { if (son && !pause && son.state !== 'running') son.resume().catch(() => {}); });
function volume() { if (gain) gain.gain.value = ($('volume').value / 100) ** 1.5; }

/* ---------- marche ---------- */
function image() {
  clavier();
  const n = M._web_image();
  images++;
  if (n > 0 && noeud) { const p = M._web_son() >> 1; noeud.port.postMessage(M.HEAP16.slice(p, p + n)); }
  return n;
}
function montre() { const p = M._web_points(); trame.data.set(M.HEAPU8.subarray(p, p + 262144)); dessin.putImageData(trame, 0, 0); }
function boucle(t) {
  requestAnimationFrame(boucle);
  const passe = Math.min(t - avant, 100);
  avant = t;
  if (!marche || pause) return;
  manettes();
  retard += passe;
  let fait = false;
  while (retard >= duree) {
    retard -= duree; fait = true;
    if (image() < 0) { const fin = performance.now() + 12; while (performance.now() < fin && image() < 0); retard = 0; }     /* cassette : au plus vite */
  }
  if (fait) montre();
  if (images % 25 < 2) { lecteurs(true); papier(); }
}
function enPause(v) { pause = v; $('pause').setAttribute('aria-pressed', v); if (son) v ? son.suspend() : son.resume(); if (v) lacheTout(); else ecran.focus(); }

async function demarre() {
  if (marche) return;
  marche = true; retard = 0; $('depart').hidden = true;
  ecran.focus();
  await ouvreSon();
}

$('depart').onclick = demarre;
$('relance').onclick = () => { if (!M) return; relance(); if (pause) enPause(false); ecran.focus(); };
$('pause').onclick = () => { if (marche) enPause(!pause); };
$('volume').oninput = volume;
$('volume').onchange = () => ecran.focus();
function grand(v) { $('cadre').classList.toggle('grand', v); $('reduit').hidden = !v; ecran.focus(); }
$('reduit').onclick = () => grand(false);
$('plein').onclick = async () => {
  if (!$('cadre').requestFullscreen) { grand(true); return; }
  try { await $('cadre').requestFullscreen(); if (navigator.keyboard && navigator.keyboard.lock) await navigator.keyboard.lock(); } catch { dit('Plein écran refusé par le navigateur.', true); }
  ecran.focus();
};
$('montre-clavier').onclick = () => { choixClavier = true; montreClavier($('clavier').hidden); ecran.focus(); };
for (const b of document.querySelectorAll('[data-volet]')) b.onclick = () => volet(b.getAttribute('aria-pressed') === 'true' ? '' : b.dataset.volet);
$('ferme').onclick = () => volet('');
function crt(v) { $('cadre').classList.toggle('crt', v); $('crt').setAttribute('aria-pressed', v); }
$('crt').onclick = () => { const v = !$('cadre').classList.contains('crt'); crt(v); try { localStorage.setItem('phosquale_crt', v ? '1' : '0'); } catch { /* stockage refusé */ } ecran.focus(); };
try { crt(localStorage.getItem('phosquale_crt') === '1'); } catch { /* stockage refusé */ }
$('retour').hidden = !location.pathname.startsWith('/squale/');            /* sur Prophet : retour au catalogue */
$('ouvre').onclick = () => demande(-1);
$('fichier').onchange = async e => { const f = e.target.files[0]; if (f && M) ouvre(f.name, new Uint8Array(await f.arrayBuffer()), vers); };
$('papier-enregistre').onclick = () => enregistre('impression.txt', F.readFile('/papier.txt'), 'text/plain');
$('papier-efface').onclick = () => { F.writeFile('/papier.txt', ''); papier(); };
addEventListener('dragover', e => { e.preventDefault(); document.body.classList.add('depot'); });
addEventListener('dragleave', e => { if (!e.relatedTarget) document.body.classList.remove('depot'); });
addEventListener('drop', async e => { e.preventDefault(); document.body.classList.remove('depot'); const f = e.dataTransfer.files[0]; if (f && M) { const o = new Uint8Array(await f.arrayBuffer()); demarre(); ouvre(f.name, o, -1); } });
addEventListener('beforeunload', e => { if (M && [0, 1].some(l => M._web_etat(l) === 2)) e.preventDefault(); });
document.addEventListener('visibilitychange', () => { if (son && !pause) document.hidden ? son.suspend() : son.resume(); if (document.hidden) lacheTout(); });

/* ---------- départ : ?p=PROGRAMME, ou ?media=/chemin/du/fichier sur ce même site ---------- */
(async () => {
  try {
    M = await Phosquale({ print() {}, printErr: t => console.warn(t) });
    F = M.FS;
    for (const d of ['/d0', '/d1', '/k']) F.mkdir(d);
    if (!M._web_debut()) throw new Error('mémoire insuffisante');
    duree = M._web_duree() / 1000;
    const presents = await (await fetch('supports/liste.json')).json();
    for (const [cle, p] of Object.entries(PROGRAMMES)) {
      if (p.fiche || ![p.cartouche, ...(p.disques || [])].every(n => !n || presents.includes(n))) continue;
      const b = bouton(p.nom, async () => { await lance(cle); if (actuel === cle) { volet(''); demarre(); } });
      b.dataset.cle = cle; $('programmes').append(b);
    }
    faitClavier();
    const q = new URLSearchParams(location.search), media = q.get('media'), p = q.get('p');
    if (media && /^\/[^/\\]/.test(media)) {
      const nom = decodeURIComponent(media.split('/').pop());
      ouvre(nom, await telecharge(media), -1);
      const cle = Object.keys(PROGRAMMES).find(k => [PROGRAMMES[k].cartouche, (PROGRAMMES[k].disques || [])[0], PROGRAMMES[k].fiche].includes(nom));
      choisi(cle || null); dit('');
    } else await lance(p && $('programmes').querySelector('[data-cle="' + CSS.escape(p) + '"]') ? p : 'invasion');
    $('depart').textContent = 'Démarrer'; $('depart').disabled = false; $('depart').focus();
    requestAnimationFrame(t => { avant = t; boucle(t); });
  } catch (e) { $('depart').textContent = 'Démarrage impossible'; dit(e.message, true); }
  window.phosquale = { M, avance(n) { while (n-- > 0) image(); montre(); papier(); lecteurs(true); }, pause: enPause, etat: () => ({ images, actuel, duree, son: son && son.state }) };     /* pour les essais */
})();
})();
