#!/usr/bin/env python3
# page.h : page web compressee, et l'emulateur, charge a part
import gzip, zlib
p = open('page.html', 'rb').read(); e = open('emul.js', 'rb').read(); u = open('emulpage.js', 'rb').read()
assert p.count(b'/*emul.js*/') == 1 and u.count(b'VERSION_EMUL') == 1
u = u.replace(b'VERSION_EMUL', b'%08x' % zlib.crc32(e))
def tableau(n, d): return 'static const unsigned char %s[] = {' % n + ','.join(map(str, gzip.compress(d, 9, mtime=0))) + '};\n'
open('page.h', 'w').write('// genere depuis page.html, emul.js et emulpage.js\n' + tableau('PAGE', p.replace(b'/*emul.js*/', u)) + tableau('EMUL', e))
