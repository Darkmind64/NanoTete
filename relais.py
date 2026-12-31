#!/usr/bin/env python3
"""Relais NanoTete : fait le lien entre le Pico et le PC (IA Ollama, impressions, météo, actualités, agenda).

Le TO7 écrit IAQxx.DAT (1re ligne : IA, METEO, ACTUS, AGENDA ou VILLE ; 2e ligne : le texte) ; la réponse est déposée
dans IARxx.DAT, sur la même disquette. Réglages : ..\\relais.json. Seule la bibliothèque standard de Python est utilisée.
"""
import datetime as dt, html, json, os, re, struct, subprocess, sys, textwrap, time, unicodedata, zlib
import urllib.error, urllib.parse, urllib.request
import xml.etree.ElementTree as ET

ICI = os.path.dirname(os.path.abspath(__file__))
RACINE = os.environ.get('NANOTETE') or os.path.dirname(ICI)
REGLAGES = {'modele': 'gemma4:12b', 'ollama': 'http://127.0.0.1:11434', 'ville': '', 'lat': None, 'lon': None, 'agenda': '',
            'actus': 'https://www.francetvinfo.fr/titres.rss', 'imprimante': '', 'pdf': True}
JOURS = ['lundi', 'mardi', 'mercredi', 'jeudi', 'vendredi', 'samedi', 'dimanche']
LARGE = 38


class Erreur(Exception):
    """Message destiné à l'écran du TO7."""


def chemin(n): return os.path.join(RACINE, n)
def lit(n, d=''):
    try:
        with open(chemin(n), encoding='utf-8-sig') as f: return f.read().strip()
    except OSError: return d
def lit_json(n, d):
    try: return {**d, **json.loads(lit(n, '{}') or '{}')}
    except ValueError: return dict(d)
def ecrit_json(n, v):
    with open(chemin(n) + '.tmp', 'w', encoding='utf-8') as f: json.dump(v, f, ensure_ascii=False, indent=1)
    os.replace(chemin(n) + '.tmp', chemin(n))
def note(t):
    l = f'{dt.datetime.now():%Y-%m-%d %H:%M:%S}  {t}'
    p = chemin('relais.log')
    try:
        if os.path.exists(p) and os.path.getsize(p) > 300000: os.replace(p, p + '.1')
        with open(p, 'a', encoding='utf-8') as f: f.write(l + '\n')
    except OSError: pass
    if sys.stdout: print(l, flush=True)


# ---- le Pico ----
class Pico:
    def __init__(self):
        self.hote = os.environ.get('NANOTETE_HOTE') or lit('ip.txt')
        self.cle = lit('cle.txt')
        self.sans_proxy = urllib.request.build_opener(urllib.request.ProxyHandler({}))

    def appel(self, quoi, args=None, corps=None):
        u = f'http://{self.hote}/{quoi}' + ('?' + urllib.parse.urlencode(args, quote_via=urllib.parse.quote) if args else '')
        r = urllib.request.Request(u, data=corps, headers={'X-Cle': self.cle} if corps is not None else {})
        for k in range(12):
            try:
                with self.sans_proxy.open(r, timeout=20) as x: return x.read()
            except urllib.error.HTTPError as e:
                if e.code != 503 or k == 11: raise
                time.sleep(0.25)

    def json(self, quoi, args=None): return json.loads(self.appel(quoi, args).decode('utf-8', 'replace'))

    def fichier(self, d, f):
        """Contenu, ou None si le fichier n'existe pas."""
        try: return self.appel('fichier', {'d': d, 'f': f})
        except urllib.error.HTTPError as e:
            if e.code == 409: return None
            raise


# ---- textes du TO7 ----
ACCENTS = {'\u0300': 65, '\u0301': 66, '\u0302': 67, '\u0308': 72, '\u0327': 75}
def simple(t):
    """Remplace ce que le TO7 ne sait pas écrire (à faire avant de couper les lignes)."""
    t = re.sub(r' *° *C\b', ' degrés', t).replace('°', ' deg.').replace('œ', 'oe').replace('Œ', 'OE').replace('æ', 'ae')
    return t.translate({8217: "'", 8216: "'", 171: '"', 187: '"', 8220: '"', 8221: '"', 8211: '-', 8212: '-', 8230: '...', 160: ' ', 8239: ' ', 8364: ' euros', 215: 'x', 247: '/', 178: '2', 179: '3'})
def vers_to(t):
    o = bytearray()
    for c in simple(t):
        d = unicodedata.normalize('NFD', c)
        if ord(c) < 128: o.append(ord(c))
        elif len(d) > 1 and d[1] in ACCENTS and ord(d[0]) < 128:
            if d[0].islower(): o += bytes([22, ACCENTS[d[1]]])
            o.append(ord(d[0]))
        elif ord(d[0]) < 128: o.append(ord(d[0]))
    return bytes(o)
def de_to(b):
    inv = {v: k for k, v in ACCENTS.items()}; s = ''; i = 0
    while i < len(b):
        if b[i] == 22 and i + 2 < len(b) and b[i + 1] in inv: s += unicodedata.normalize('NFC', chr(b[i + 2]) + inv[b[i + 1]]); i += 3; continue
        if 32 <= b[i] < 127 or b[i] in (10, 12, 13): s += chr(b[i])
        i += 1
    return s.replace('\r\n', '\n').replace('\r', '\n')
def entete(d, typ=1, mode=255):
    n = len(d) + 128; j = dt.date.today(); q = bytes([j.year % 100, j.month, j.day])
    return b'*NRUSTL*' + b' ' * 8 + bytes([1, typ, mode, n & 255, n >> 8 & 255, n >> 16, 0, 0, 3, 3]) + q + q + bytes([2, 1]) + bytes(94) + d
def sans_entete(b): return b[128:(b[19] | b[20] << 8 | b[21] << 16) or None] if b[:8] == b'*NRUSTL*' else b
def lignes(t, maxi=400):
    """Texte libre -> lignes de 38 colonnes, sans la mise en forme Markdown."""
    t = simple(t); t = re.sub(r'```\w*', '', t); t = re.sub(r'\*\*(?=\S)|(?<=\S)\*\*|`', '', t)
    o = []
    for l in t.strip().split('\n'):
        l = re.sub(r'^\s*#+\s*', '#', l.rstrip()); l = re.sub(r'^\s*[•*]\s+', '- ', l)
        titre = l.startswith('#')
        if not l: 
            if o and o[-1]: o.append('')
            continue
        o += [('#' if titre else '') + x for x in textwrap.wrap(l.lstrip('#'), LARGE, subsequent_indent='  ' if l.startswith('- ') else '')]
    return o[:maxi]


# ---- IA ----
fils = {}
def ia(R, poste, q):
    if q.strip().upper() in ('NOUVEAU', 'NOUVEAU.', ''):
        fils.pop(poste, None); return ["D'accord, on change de sujet."]
    f = fils.setdefault(poste, [])
    s = ("Tu réponds à la question posée, directement et en français correct avec tous ses accents. Tutoie. Pas de salutation, pas de commentaire sur "
         "la question, sur l'heure ou sur la machine, pas de relance à la fin. Texte simple, sans tableau, emoji ni mise en forme. 80 mots au plus, "
         "sauf si on te demande plus long. Si tu n'es pas sûr d'un fait, dis-le en quelques mots au lieu d'inventer. "
         "Ne donne un programme que si on te le demande : alors en BASIC 1.0 Microsoft du TO7/70, lignes numérotées de 38 caractères au plus.\n"
         "Contexte, à n'utiliser que si la question porte dessus : la personne écrit depuis un ordinateur Thomson TO7/70 (1984, processeur 6809E, 1 MHz) "
         "relié à un nanoréseau. Le nanoréseau est un réseau local à 500 kbit/s conçu à l'université de Lille (USTL) et commercialisé par la société Léanord ; "
         "il équipait les écoles françaises avec le plan Informatique pour tous de 1985 : jusqu'à 31 postes Thomson MO5 et TO7/70 autour d'un PC serveur. "
         "Ici, le serveur est un Raspberry Pi Pico 2 W.\n"
         f"Date et heure, à ne donner que si on les demande : {JOURS[dt.date.today().weekday()]} {dt.datetime.now():%d/%m/%Y, %H:%M}.")
    m = [{'role': 'system', 'content': s}] + f + [{'role': 'user', 'content': q}]
    d = {'model': R['modele'], 'messages': m, 'stream': False, 'think': False, 'options': {'num_ctx': 16384, 'num_predict': 700}}
    for _ in range(2):
        try:
            r = urllib.request.Request(R['ollama'] + '/api/chat', json.dumps(d).encode(), {'Content-Type': 'application/json'})
            with urllib.request.urlopen(r, timeout=85) as x: t = json.loads(x.read())['message']['content']
            break
        except urllib.error.HTTPError as e:
            if e.code == 400 and 'think' in d: d.pop('think'); continue
            if e.code == 404: raise Erreur(f"Le modèle {R['modele']} n'est pas installé dans Ollama.")
            raise Erreur(f"Ollama a répondu une erreur ({e.code}).")
        except OSError: raise Erreur("Ollama ne répond pas sur le PC.")
    t = re.sub(r'<think>.*?</think>', '', t, flags=re.S).strip()
    if not t: raise Erreur("L'IA n'a rien répondu.")
    f += [{'role': 'user', 'content': q}, {'role': 'assistant', 'content': t}]; del f[:-12]
    return lignes(t)


# ---- météo, actualités, agenda ----
def web(u, delai=15):
    r = urllib.request.Request(u, headers={'User-Agent': 'NanoTete/2.8'})
    try:
        with urllib.request.urlopen(r, timeout=delai) as x: return x.read()
    except OSError: raise Erreur("Pas de réponse d'Internet.")
CIEL = {0: 'grand soleil', 1: 'plutôt dégagé', 2: 'nuages épars', 3: 'couvert', 45: 'brouillard', 48: 'brouillard givrant', 51: 'bruine légère', 53: 'bruine', 55: 'forte bruine',
        56: 'bruine verglaçante', 57: 'bruine verglaçante', 61: 'pluie faible', 63: 'pluie', 65: 'forte pluie', 66: 'pluie verglaçante', 67: 'pluie verglaçante', 71: 'neige faible',
        73: 'neige', 75: 'forte neige', 77: 'neige en grains', 80: 'averses', 81: 'averses', 82: 'fortes averses', 85: 'averses de neige', 86: 'averses de neige', 95: 'orages', 96: 'orages, grêle', 99: 'orages, grêle'}
def ville(R, nom):
    d = json.loads(web('https://geocoding-api.open-meteo.com/v1/search?' + urllib.parse.urlencode({'name': nom.strip(), 'count': 10, 'language': 'fr', 'format': 'json'})))
    l = d.get('results') or []
    if not l: raise Erreur(f"Ville introuvable : {nom}")
    v = next((x for x in l if x.get('country_code') == 'FR'), l[0])
    g = lit_json('relais.json', REGLAGES); g.update(ville=v['name'], lat=v['latitude'], lon=v['longitude']); ecrit_json('relais.json', g); R.update(g)
    return [f"#Ville choisie : {v['name']}", f"({v.get('admin2') or v.get('admin1') or v.get('country', '')})", ''] + meteo(R)
def meteo(R):
    if R['lat'] is None: raise Erreur("Choisis d'abord ta ville avec le choix 4.")
    d = json.loads(web('https://api.open-meteo.com/v1/forecast?' + urllib.parse.urlencode({'latitude': R['lat'], 'longitude': R['lon'], 'timezone': 'auto', 'forecast_days': 4,
        'current': 'temperature_2m,apparent_temperature,weather_code,wind_speed_10m', 'daily': 'weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,sunrise,sunset'})))
    c, j = d['current'], d['daily']; n = lambda x: '?' if x is None else str(round(x))
    o = [f"#Météo à {R['ville']}"[:LARGE + 1], '', f"Maintenant : {n(c['temperature_2m'])} degrés", f"  {CIEL.get(c['weather_code'], '?')}, ressenti {n(c['apparent_temperature'])}", f"  vent {n(c['wind_speed_10m'])} km/h", '']
    for i, x in enumerate(j['time']):
        q = ["Aujourd'hui", 'Demain'][i] if i < 2 else JOURS[dt.date.fromisoformat(x).weekday()].capitalize()
        o += [f"#{q} : {n(j['temperature_2m_min'][i])} à {n(j['temperature_2m_max'][i])} degrés", f"  {CIEL.get(j['weather_code'][i], '?')}, pluie {n(j['precipitation_probability_max'][i])} %"]
    return o + ['', f"Soleil : {j['sunrise'][0][11:]} à {j['sunset'][0][11:]}"]
def actus(R):
    try: r = ET.fromstring(web(R['actus']))
    except ET.ParseError: raise Erreur("Les actualités sont illisibles.")
    o = ['#Actualités' + (f" ({r.findtext('channel/title')})" if r.findtext('channel/title') else '')[:27], '']
    for i in r.iter('item'):
        t = html.unescape(re.sub(r'<[^>]+>', '', i.findtext('title') or '')).strip()
        if t: o += textwrap.wrap('- ' + simple(t), LARGE, subsequent_indent='  ')
        if len(o) > 45: break
    return o
def ics_date(v, p):
    """Date iCal -> (datetime local sans fuseau, journée entière)."""
    v = v.strip()
    if 'VALUE=DATE' in p.upper().replace('VALUE=DATE-TIME', '') or len(v) == 8: return dt.datetime.strptime(v[:8], '%Y%m%d'), True
    d = dt.datetime.strptime(v[:15], '%Y%m%dT%H%M%S')
    if v.endswith('Z'): return d.replace(tzinfo=dt.timezone.utc).astimezone().replace(tzinfo=None), False
    z = re.search(r'TZID="?([^";:]+)', p, re.I)
    if z:
        try:
            from zoneinfo import ZoneInfo
            return d.replace(tzinfo=ZoneInfo(z[1])).astimezone().replace(tzinfo=None), False
        except Exception: pass                      # base des fuseaux absente : heure prise telle quelle
    return d, False
def occurrences(deb, regle, sauf, a, b):
    """Dates d'un événement entre a et b (exclu), répétitions usuelles comprises."""
    if not regle: return [deb] if a <= deb < b else []
    r = dict(x.split('=', 1) for x in regle.upper().split(';') if '=' in x); pas = max(1, int(r.get('INTERVAL', 1))); f = r.get('FREQ')
    fin = b
    if 'UNTIL' in r: fin = min(b, ics_date(r['UNTIL'], '')[0] + dt.timedelta(days=1 if len(r['UNTIL']) == 8 else 0, seconds=1))
    nb = int(r['COUNT']) if 'COUNT' in r else None
    js = [x for x in r.get('BYDAY', '').split(',') if x]; code = ['MO', 'TU', 'WE', 'TH', 'FR', 'SA', 'SU']
    o, vus, j = [], 0, deb
    def rang(x):                                    # 2TU : 2e mardi ; -1FR : dernier vendredi
        m = re.match(r'([+-]?\d+)?(\w\w)$', x)
        if not m or code[j.weekday()] != m[2]: return False
        if not m[1]: return True
        k = int(m[1]); dernier = (j.replace(day=28) + dt.timedelta(days=4)).replace(day=1) - dt.timedelta(days=1)
        return (j.day - 1) // 7 + 1 == k if k > 0 else (dernier.day - j.day) // 7 + 1 == -k
    lundi = deb.date() - dt.timedelta(days=deb.weekday())
    while j < fin and (nb is None or vus < nb):
        if f == 'DAILY': ok = (j - deb).days % pas == 0 and (not js or rang(js[0]) or any(rang(x) for x in js))
        elif f == 'WEEKLY': ok = ((j.date() - lundi).days // 7) % pas == 0 and (any(rang(x) for x in js) if js else j.weekday() == deb.weekday())
        elif f == 'MONTHLY':
            ok = ((j.year - deb.year) * 12 + j.month - deb.month) % pas == 0 and (any(rang(x) for x in js) if js else j.day in [int(x) for x in r.get('BYMONTHDAY', str(deb.day)).split(',')])
        elif f == 'YEARLY': ok = (j.year - deb.year) % pas == 0 and (j.month, j.day) == (deb.month, deb.day)
        else: return [deb] if a <= deb < b else []
        if ok:
            vus += 1
            if j >= a and j not in sauf: o.append(j)
        j += dt.timedelta(days=1)
    return o
def agenda_lit(t, a, b):
    t = re.sub(r'\r?\n[ \t]', '', t); o, remplace, ev = [], set(), []
    for bloc in re.findall(r'BEGIN:VEVENT\r?\n(.*?)END:VEVENT', t, re.S):
        bloc = re.sub(r'BEGIN:VALARM.*?END:VALARM\r?\n?', '', bloc, flags=re.S)
        e = {'sauf': []}
        for l in bloc.splitlines():
            m = re.match(r'([A-Z-]+)((?:;[^:"]*(?:"[^"]*")?)*):(.*)', l)
            if not m: continue
            if m[1] == 'EXDATE': e['sauf'] += [ics_date(x, m[2])[0] for x in m[3].split(',')]
            else: e.setdefault(m[1], (m[3], m[2]))
        if 'DTSTART' in e and e.get('STATUS', ('',))[0] != 'CANCELLED': ev.append(e)
        if 'RECURRENCE-ID' in e: remplace.add((e.get('UID', ('',))[0], ics_date(*e['RECURRENCE-ID'])[0]))
    for e in ev:
        d, entier = ics_date(*e['DTSTART']); u = e.get('UID', ('',))[0]; seul = 'RECURRENCE-ID' in e
        s = re.sub(r'\\([,;\\])', r'\1', e.get('SUMMARY', ('(sans titre)',))[0].replace('\\n', ' '))
        for x in occurrences(d, '' if seul else e.get('RRULE', ('',))[0], e['sauf'], a, b):
            if seul or (u, x) not in remplace: o.append((x, not entier, s))
    return sorted(set(o))
def agenda(R):
    if not R['agenda']: raise Erreur("Agenda pas encore relié. Sur le PC, lance le script agenda.ps1 du dossier NanoTete.")
    a = dt.datetime.combine(dt.date.today(), dt.time()); l = agenda_lit(web(R['agenda']).decode('utf-8', 'replace'), a, a + dt.timedelta(days=7))
    o, vu = ['#Les 7 prochains jours'], None
    for d, h, s in l:
        if d.date() != vu: vu = d.date(); o += ['', f"#{JOURS[d.weekday()].capitalize()} {d:%d/%m}"]
        o += textwrap.wrap((f'{d:%H:%M} ' if h else '') + simple(s), LARGE, subsequent_indent='      ')
    return o if l else o + ['', 'Rien de prévu.']


# ---- impressions ----
PAL = [(0, 0, 0), (255, 0, 0), (0, 255, 0), (255, 255, 0), (0, 0, 255), (255, 0, 255), (0, 255, 255), (255, 255, 255),
       (187, 187, 187), (221, 119, 119), (119, 221, 119), (221, 221, 119), (119, 119, 221), (221, 119, 238), (187, 255, 255), (238, 187, 0)]
def lit_map(b):
    """Image .MAP -> plans de forme et de couleur (8000 octets chacun), ou None."""
    try:
        p = 5 if b[0] == 0 and not b[3] and not b[4] else 0
        if b[p]: return None
        w, h = b[p + 1] + 1, (b[p + 2] + 1) * 8; p += 3; plans = []
        if w > 40 or h > 200: return None
        for _ in range(2):
            o, i = bytearray(8000), 0
            while True:
                r = b[p]; p += 1
                if r: v = [b[p]] * r; p += 1
                else:
                    m = b[p]; p += 1
                    if not m: break
                    v = b[p:p + m]; p += m
                for x in v:
                    if i // h < 40: o[i % h * 40 + i // h] = x
                    i += 1
            plans.append(o)
        return plans if len(b) > 200 else None
    except IndexError: return None
def bmp(plans):
    f, c = plans; o = bytearray()
    for y in range(199, -1, -1):
        for x in range(40):
            k = c[y * 40 + x]; e, a = PAL[k & 7 | (~k & 128) >> 4], PAL[k >> 3 & 7 | (~k & 64) >> 3]
            for z in range(7, -1, -1): r, v, bl = a if f[y * 40 + x] >> z & 1 else e; o += bytes([bl, v, r])
    return b'BM' + struct.pack('<IIIIiiHHIIiiII', 54 + len(o), 0, 54, 40, 320, 200, 1, 24, 0, len(o), 2835, 2835, 0, 0) + o
def ecrit_pdf(sortie, titre, texte=None, plans=None):
    """PDF A4 : texte en Courier 80 colonnes (saut de page sur FF), ou image d'écran."""
    ch = lambda t: t.encode('cp1252', 'replace').replace(b'\\', b'\\\\').replace(b'(', b'\\(').replace(b')', b'\\)')
    pages, objs = [], [b'<</Type/Catalog/Pages 2 0 R>>', b'', b'<</Type/Font/Subtype/Type1/BaseFont/Courier/Encoding/WinAnsiEncoding>>']
    if plans:
        d = bmp(plans)[54:]; rvb = b''.join(bytes(v for x in range(320) for v in (d[(y * 320 + x) * 3 + 2], d[(y * 320 + x) * 3 + 1], d[(y * 320 + x) * 3])) for y in range(199, -1, -1))
        z = zlib.compress(rvb, 9); objs.append(b'<</Type/XObject/Subtype/Image/Width 320/Height 200/ColorSpace/DeviceRGB/BitsPerComponent 8/Filter/FlateDecode/Length %d>>\nstream\n' % len(z) + z + b'\nendstream')
        pages = [b'q 480 0 0 300 57 490 cm /I Do Q\n']
    else:
        for bloc in texte.rstrip().split('\f'):
            l = [x[i:i + 80] for x in bloc.strip('\n').split('\n') for i in range(0, max(len(x), 1), 80)]
            for i in range(0, len(l), 62): pages.append(b'BT /F 10 Tf 12 TL 57 790 Td\n' + b''.join(b'(' + ch(x) + b") '\n" for x in l[i:i + 62]) + b'ET\n')
    kids = []
    for n, p in enumerate(pages, 1):
        p += b'BT /F 8 Tf 0.5 g 57 25 Td (' + ch(f'Nanoréseau - {titre} - page {n}/{len(pages)}') + b') Tj ET'
        z = zlib.compress(p); objs.append(b'<</Filter/FlateDecode/Length %d>>\nstream\n' % len(z) + z + b'\nendstream')
        objs.append(b'<</Type/Page/Parent 2 0 R/MediaBox[0 0 595 842]/Contents %d 0 R/Resources<</Font<</F 3 0 R>>%s>>>>' % (len(objs), b'/XObject<</I 4 0 R>>' if plans else b'')); kids.append(b'%d 0 R' % len(objs))
    objs[1] = b'<</Type/Pages/Count %d/Kids[%s]>>' % (len(kids), b' '.join(kids))
    o = bytearray(b'%PDF-1.4\n%\xe2\xe3\xcf\xd3\n'); pos = []
    for n, x in enumerate(objs, 1): pos.append(len(o)); o += b'%d 0 obj\n' % n + x + b'\nendobj\n'
    x = len(o); o += b'xref\n0 %d\n0000000000 65535 f \n' % (len(objs) + 1) + b''.join(b'%010d 00000 n \n' % p for p in pos)
    o += b'trailer\n<</Size %d/Root 1 0 R>>\nstartxref\n%d\n%%%%EOF\n' % (len(objs) + 1, x)
    with open(sortie, 'wb') as f: f.write(o)
def imprime(src, titre, imprimante='', copies=1):
    c = [os.path.join(os.environ.get('SystemRoot', r'C:\Windows'), r'System32\WindowsPowerShell\v1.0\powershell.exe'), '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', os.path.join(ICI, 'imprime.ps1'), '-Source', src, '-Titre', titre, '-Copies', str(copies)]
    if imprimante: c += ['-Imprimante', imprimante]
    r = subprocess.run(c, capture_output=True, text=True, errors='replace', timeout=120, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    if r.returncode: raise RuntimeError((r.stderr or r.stdout).strip()[:300])
def listings(R, P, E):
    """Chaque listing terminé devient un PDF ; ceux envoyés à l'imprimante 1, 2 ou 3 sortent aussi sur papier."""
    dossier = chemin('impressions'); os.makedirs(dossier, exist_ok=True)
    presents = []
    for f in P.json('impressions'):
        nom, taille, poste, mode, date, ex, clos = f
        if not clos: continue
        k = f'{nom}|{taille}|{date}'; presents.append(k)
        if k in E['faits']: continue
        b = P.appel('impression', {'f': nom}); num, corps = b[2], b[16:]
        src = os.path.join(dossier, '.en-cours'); m = lit_map(corps); t = None if m else de_to(sans_entete(corps)); src += '.bmp' if m else '.txt'
        base = f"{dt.datetime.now():%Y-%m-%d-%H%M%S}-{'poste' + str(poste) if poste else 'serveur'}-{nom.split('.')[0]}"
        titre = f"{'Poste ' + str(poste) if poste else 'Serveur'}, {date}"
        try:
            if R['pdf']: ecrit_pdf(os.path.join(dossier, base + '.pdf'), titre, t, m); note(f'{nom} : {base}.pdf')
            if num:
                with open(src, 'wb') as f: f.write(bmp(m) if m else t.encode('utf-8-sig'))
                imprime(src, titre, imprimante=R['imprimante'], copies=max(1, min(ex, 10))); note(f'{nom} : envoyé à l\'imprimante')
        except Exception as e: note(f'{nom} : impression impossible, {e}')
        finally: os.path.exists(src) and os.remove(src)
        E['faits'].append(k); ecrit_json('relais_etat.json', E)
    E['faits'] = [k for k in E['faits'] if k in presents]


# ---- boucle ----
def repond(R, P, poste):
    nq, nr = f'IAQ{poste:02d}.DAT', f'IAR{poste:02d}.DAT'
    m = [d for d in P.json('disques')['montage'] if d]
    for d in dict.fromkeys(m):
        b = P.fichier(d, nq)
        if b is None: continue
        l = de_to(sans_entete(b)).split('\n'); quoi, texte = l[0].strip().upper(), ' '.join(l[1:]).strip()
        t0 = time.time()
        try:
            o = {'IA': lambda: ia(R, poste, texte), 'METEO': lambda: meteo(R), 'ACTUS': lambda: actus(R), 'AGENDA': lambda: agenda(R), 'VILLE': lambda: ville(R, texte)}.get(quoi, lambda: ['Demande inconnue.'])()
        except Erreur as e: o = lignes(str(e))
        except Exception as e: note(f'{quoi} : {type(e).__name__} {e}'); o = ['Le relais du PC a rencontré', 'une erreur. Voir relais.log.']
        P.appel('suppr', {'d': d, 'f': nq}, b'')            # seulement maintenant : un relais arrêté en route reprendra la question
        P.appel('fichier', {'d': d, 'f': nr}, entete(b'\r\n'.join(vers_to(x) for x in o) + b'\r\n'))
        note(f'poste {poste} : {quoi} en {time.time() - t0:.1f} s, {len(o)} lignes')
def boucle(duree=None):
    P = Pico(); E = lit_json('relais_etat.json', {'faits': []}); n, ecrit, muet, prochain, debut = None, set(), 0, 0, time.time()
    note(f'relais en route vers {P.hote}')
    while duree is None or time.time() - debut < duree:
        try:
            R = lit_json('relais.json', REGLAGES)
            s = P.json('suivi', {'n': n or 0})
            if n is None or s['n'] < n:                                         # premier passage, ou Pico redémarré
                evts = []; prochain = 0; ecrit.clear()
                for q in {f[0] for d in P.json('disques')['disques'] for f in d['f']}:      # questions restées sans réponse
                    if re.fullmatch(r'IAQ\d\d\.DAT', q): repond(R, P, int(q[3:5]))
            else: evts = s['evts']
            n = s['n']
            for t, p, y, a, b, x in evts:
                if y == 2 and a == 9 and b in (37, 39) and x == f'IAQ{p:02d}.DAT': ecrit.add(p)
                elif y == 15 and b == 9 << 8 | 42 and p in ecrit: ecrit.discard(p); repond(R, P, p)
                elif y == 12: prochain = 0
            if time.time() > prochain: listings(R, P, E); prochain = time.time() + 300
            if muet: note('Pico retrouvé')
            muet = 0
        except (OSError, ValueError) as e:
            muet += 1
            if muet == 3: note(f'Pico injoignable : {e}')
        except Exception as e: note(f'{type(e).__name__} : {e}'); time.sleep(5)
        time.sleep(0.7 if not muet else min(30, 2 * muet))


if __name__ == '__main__':
    if not os.path.exists(chemin('relais.json')): ecrit_json('relais.json', REGLAGES)
    import socket
    verrou = socket.socket()
    for k in range(20):                             # un seul relais à la fois ; l'ancien a le temps de s'arrêter
        try: verrou.bind(('127.0.0.1', int(os.environ.get('NANOTETE_VERROU', 48733)))); break
        except OSError: time.sleep(1)
    else: note('un autre relais tourne déjà'); sys.exit(1)
    boucle(float(sys.argv[1]) if len(sys.argv) > 1 else None)
