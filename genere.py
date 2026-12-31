#!/usr/bin/env python3
# page.h : page web compressee
import gzip
z = gzip.compress(open('page.html', 'rb').read(), 9, mtime=0)
open('page.h', 'w').write('// genere depuis page.html\nstatic const unsigned char PAGE[] = {' + ','.join(map(str, z)) + '};\n')
