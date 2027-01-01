#!/usr/bin/env python3
# page.h : page web compressee, avec l'emulateur
import gzip
p = open('page.html', 'rb').read(); assert p.count(b'/*emul.js*/') == 1
z = gzip.compress(p.replace(b'/*emul.js*/', open('emul.js', 'rb').read()), 9, mtime=0)
open('page.h', 'w').write('// genere depuis page.html\nstatic const unsigned char PAGE[] = {' + ','.join(map(str, z)) + '};\n')
