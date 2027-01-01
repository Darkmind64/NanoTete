#!/usr/bin/env python3
"""Prepare la disquette SYSTEME (lecteur A) avec les fichiers d'epoque, qui ne sont pas fournis avec NanoTete.

    python systeme.py nr33to7.zip basicrom.zip nr33.zip          -> disques/SYSTEME
    python systeme.py --firmware nr33to7.zip basicrom.zip nr33.zip  -> aussi files_prive.h (modules integres a TON firmware)

Accepte des archives .zip, des images de disquette PC (.360, .img, .ima) et des fichiers seuls. L'ordre compte : le dernier
BASIC.TO7 valable l'emporte, et la version du 6 novembre 1986 (basicrom.zip) est toujours preferee : celle de 1985 plante sur EOF.
"""
import io, os, sys, zipfile
ICI = os.path.dirname(os.path.abspath(__file__))
VOULUS = ['MENU.TO7', 'BASIC.TO7', 'NRDOS.TO7', 'MENU.MO5', 'BASIC.MO5', 'NRDOS.MO5', 'LOGO.MO5', 'LOGORAM.MO5', 'DEPART.LOG', 'LSE.MO5', 'NR3.DAT']
SIECLE = b'\xcc19\xed\xc1'                          # DATE$ : LDD #"19" -> LDD #"20" 

def fat12(b):
    """Fichiers de la racine d'une image de disquette PC."""
    m = lambda o: b[o] | b[o + 1] << 8
    if len(b) < 1024 or m(11) != 512 or not b[13] or not b[16]: return
    fat = m(14) * 512; racine = fat + b[16] * m(22) * 512; data = racine + m(17) * 32; gr = b[13] * 512
    for i in range(m(17)):
        e = b[racine + 32 * i:][:32]
        if len(e) < 32 or not e[0]: break
        if e[0] == 0xE5 or e[11] & 0x18: continue
        n = e[:8].decode('latin1').rstrip() + '.' + e[8:11].decode('latin1').rstrip(); c = e[26] | e[27] << 8; t = int.from_bytes(e[28:32], 'little'); o = b''
        while 2 <= c < 0xFF8 and len(o) < t:
            o += b[data + (c - 2) * gr:][:gr]; w = m(fat + c * 3 // 2); c = w >> 4 if c & 1 else w & 4095
        yield n.rstrip('.'), o[:t]
def fichiers(nom, b):
    x = nom.lower().rsplit('.', 1)[-1]
    if x == 'zip':
        with zipfile.ZipFile(io.BytesIO(b)) as z:
            for i in z.infolist():
                if not i.is_dir() and i.file_size < 3000000: yield from fichiers(i.filename, z.read(i))
    elif x in ('360', 'img', 'ima'): yield from fat12(b)
    else: yield os.path.basename(nom.replace('\\', '/')).upper(), b
def taille(b): return b[19] | b[20] << 8 | b[21] << 16 if b[:8] == b'*NRUSTL*' else len(b)

def main(args):
    firmware = '--firmware' in args; args = [a for a in args if a != '--firmware']
    if not args: sys.exit(__doc__)
    T = {}
    for a in args:
        with open(a, 'rb') as f: brut = f.read()
        for n, b in fichiers(a, brut):
            if n not in VOULUS: continue
            b = b[:taille(b)]
            if n != 'NR3.DAT' and b[:8] != b'*NRUSTL*': print(f'{n} ({os.path.basename(a)}) ignore : pas un fichier nanoreseau'); continue
            if n == 'BASIC.TO7' and n in T and len(T[n]) > len(b): continue      # 9728 octets en 1986, 9216 en 1985
            if n in ('BASIC.TO7', 'BASIC.MO5') and b.count(SIECLE) == 1: b = b.replace(SIECLE, SIECLE.replace(b'19', b'20'))
            T[n] = b
    if not T: sys.exit('Aucun fichier systeme trouve.')
    d = os.path.join(ICI, 'disques', 'SYSTEME'); os.makedirs(d, exist_ok=True)
    for n, b in T.items():
        with open(os.path.join(d, n), 'wb') as f: f.write(b)
        print(f'{n:10} {len(b):6} octets' + (' (version 1986, siecle de DATE$ corrige)' if n == 'BASIC.TO7' and len(b) > 9216 else ' (version 1985 : EOF defectueux, ajoute basicrom.zip)' if n == 'BASIC.TO7' else ''))
    for x in ('TO7', 'MO5'):
        if not {f'MENU.{x}', f'BASIC.{x}'} <= T.keys(): print(f'Attention : il manque de quoi demarrer un {x}.')
    if firmware:
        m = [n for n in VOULUS if n in T and n not in ('NR3.DAT', 'LOGO.MO5', 'LOGORAM.MO5', 'DEPART.LOG', 'LSE.MO5')]; l = ','.join
        s = "// Genere par systeme.py --firmware : fichiers d'epoque, NE PAS PUBLIER\n"
        for i, n in enumerate(m): s += f'static const uint8_t F{i}[] = {{{l(map(str, T[n]))}}};\n'
        s += f"static const uint8_t NR3_DAT[] = {{{l(map(str, T.get('NR3.DAT', bytes(29))))}}};\n#define NB_FICHIERS {len(m)}\nstatic const fichier_t FICHIERS[NB_FICHIERS] = {{\n"
        for i, n in enumerate(m): a, x = n.split('.'); s += f'    {{ "{a:8}{x}", F{i}, sizeof F{i} }},\n'
        with open(os.path.join(ICI, 'files_prive.h'), 'w') as f: f.write(s + '};\n')
        print('files_prive.h ecrit : recompile le firmware.')
if __name__ == '__main__': main(sys.argv[1:])
