#!/usr/bin/env python3
# SPDX-License-Identifier: EUPL-1.2
"""La page pour navigateur dans WebKitGTK, le moteur de Safari dans sa version Linux (pas Safari lui-même).
test_web_webkit.py DOSSIER TEMPORAIRE. Il faut python3-gi et WebKit2 4.1 ; sinon l'essai le dit et ne compte pas."""
import functools, http.server, json, os, sys, threading
try:
    import gi
    gi.require_version('Gtk', '3.0'); gi.require_version('WebKit2', '4.1')
    from gi.repository import GLib, Gtk, WebKit2
except (ImportError, ValueError) as e:
    print('webkit : non essayé,', e); sys.exit(0)
dossier, T = map(os.path.abspath, sys.argv[1:3]); os.makedirs(T, exist_ok=True)
class Sert(http.server.SimpleHTTPRequestHandler):
    extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map, '.wasm': 'application/wasm', '.js': 'text/javascript'}
    def log_message(self, *a): pass
    def end_headers(self):
        self.send_header('Content-Security-Policy', "default-src 'none'; script-src 'self' 'wasm-unsafe-eval'; style-src 'self'; img-src 'self' data:; connect-src 'self'; form-action 'none'; base-uri 'none'")
        super().end_headers()
s = http.server.ThreadingHTTPServer(('127.0.0.1', 0), functools.partial(Sert, directory=dossier)); threading.Thread(target=s.serve_forever, daemon=True).start()
ESSAI = r'''
const dors = n => new Promise(o => setTimeout(o, n)), $ = i => document.getElementById(i), r = { agent: navigator.userAgent, erreurs: [] };
addEventListener('error', e => r.erreurs.push(e.message)); addEventListener('unhandledrejection', e => r.erreurs.push(String(e.reason)));
for (let i = 0; i < 100 && !(window.phosquale && !$('depart').disabled); i++) await dors(100);
if (!window.phosquale) return JSON.stringify({ ...r, bloque: $('message').textContent });
const P = window.phosquale; $('depart').click(); await dors(1200);
const a = P.etat(), t = performance.now(); await dors(2500); r.vitesse = (P.etat().images - a.images) * a.duree / (performance.now() - t); r.son = P.etat().son;
const attend = async n => { const i = P.etat().images; while (P.etat().images < i + n) { P.avance(100); await dors(0); } };
await attend(900);
const tape = async (texte, n) => { for (const c of texte) { const o = { key: c === '\r' ? 'Enter' : c, code: c === '\r' ? 'Enter' : 'T' + c, bubbles: true, cancelable: true }; $('ecran').dispatchEvent(new KeyboardEvent('keydown', o)); $('ecran').dispatchEvent(new KeyboardEvent('keyup', o)); } await attend(n); };
await tape('\r', 400); await tape('BUILD 1.NOTE\r', 600); await tape('Essai 123 (a+b)="ok"\r', 400); await tape('#\r', 700);
r.voyant = $('voyant1').className; r.clavierCache = $('clavier').hidden;
P.M.ccall('web_enregistre', 'number', ['number', 'string'], [1, '/k/n.imd']);
r.texte = new TextDecoder('latin1').decode(P.M.FS.readFile('/k/n.imd')).includes('Essai 123 (a+b)="ok"');
const b = q => { const v = document.querySelector(q).getBoundingClientRect(); return [v.left, v.top, v.width, v.height].map(Math.round); };
r.rail = b('#rail'); r.ecran = b('#ecran');
const f = $('cadre').requestFullscreen; $('cadre').requestFullscreen = undefined; $('plein').click(); await dors(100); r.grand = b('#cadre'); r.fenetre = [innerWidth, innerHeight]; $('reduit').click(); r.reduit = !$('cadre').classList.contains('grand'); $('cadre').requestFullscreen = f;
if ($('clavier').hidden) $('montre-clavier').click(); await dors(300); r.clavier = b('#clavier'); r.deborde = document.documentElement.scrollWidth > innerWidth;
return JSON.stringify(r);
'''
def verifie(nom, r, large):
    e, g, k = r.get('ecran'), r.get('grand'), r.get('clavier')
    f = [] if 'bloque' not in r else ['page bloquée : ' + r['bloque']]
    if not f:
        if r['erreurs']: f.append(' | '.join(r['erreurs']))
        if not .85 < r['vitesse'] < 1.15: f.append('vitesse %.2f' % r['vitesse'])
        if not r['texte']: f.append('texte tapé absent de la disquette')
        if r['voyant'] != 'modifie': f.append('voyant du lecteur')
        if abs(e[2] / e[3] - 4 / 3) > .02 or e[0] < r['rail'][2]: f.append('écran mal placé %s' % e)
        if g != [0, 0] + r['fenetre'] or not r['reduit']: f.append('plein écran de remplacement %s' % g)
        if r['deborde']: f.append('la page déborde')
        if large != (k[1] < e[1] + e[3]): f.append('clavier mal placé %s' % k)
    print('webkit %s : %s ; vitesse %.2f, son %s' % (nom, '; '.join(f) if f else 'OK', r.get('vitesse', 0), r.get('son')))
    return len(f)
reste, rates = 2, 0
def lance(nom, l, h):
    fen = Gtk.OffscreenWindow(); fen.set_default_size(l, h)
    v = WebKit2.WebView(); reg = v.get_settings(); reg.set_property('enable-write-console-messages-to-stdout', True)
    v.set_size_request(l, h); fen.add(v); fen.show_all()
    def fini():
        global reste
        reste -= 1
        if not reste: Gtk.main_quit()
    def photo(v, res):
        v.get_snapshot_finish(res).write_to_png(os.path.join(T, 'webkit-%s.png' % nom)); fini()
    def rend(v, res):
        global rates
        try: rates += verifie(nom, json.loads(v.call_async_javascript_function_finish(res).to_string()), l > 720)
        except GLib.Error as e: rates += 1; print('ÉCHEC webkit', nom, e.message)
        v.get_snapshot(WebKit2.SnapshotRegion.VISIBLE, WebKit2.SnapshotOptions.NONE, None, photo)
    def charge(v, etat):
        if etat == WebKit2.LoadEvent.FINISHED: v.call_async_javascript_function(ESSAI, -1, None, None, None, None, rend)
    v.connect('load-changed', charge); v.load_uri('http://127.0.0.1:%d/index.html?p=sqldos' % s.server_port); return fen, v
print('WebKitGTK %d.%d.%d' % (WebKit2.get_major_version(), WebKit2.get_minor_version(), WebKit2.get_micro_version()))
gardes = [lance('ordinateur', 1280, 720), lance('telephone', 390, 760)]
def trop(): global rates; rates += 1; print('ÉCHEC webkit : trop long'); Gtk.main_quit()
GLib.timeout_add_seconds(75, trop); Gtk.main(); sys.exit(1 if rates else 0)
