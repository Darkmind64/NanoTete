#!/usr/bin/env python3
# Reunit gardien et firmware : assemble.py dossier_de_compilation -> nanotete_sniffer.bin (WiFi), .crc et .uf2 (cle USB)
import sys, struct, zlib
B = sys.argv[1] + '/'; S = b'NANOTETE-GARDIEN'
g = open(B + 'gardien.bin', 'rb').read(); a = open(B + 'nanotete_sniffer.bin', 'rb').read()
assert len(g) <= 0x4000 - 16 and len(a) <= 0x9C000, (len(g), len(a))
d = g.ljust(0x4000 - 16, b'\xff') + S + a
open('nanotete_sniffer.bin', 'wb').write(d); open('nanotete_sniffer.crc', 'w').write('%08x' % zlib.crc32(d))
ref = open(B + 'nanotete_sniffer.uf2', 'rb').read(512)          # bloc absolu (erratum RP2350-E10) produit par picotool
assert struct.unpack_from('<8I', ref)[7] == 0xE48BFF57
P = [(0x10000000 + i, d[i:i+256].ljust(256, b'\xff')) for i in range(0, len(d), 256)]
P += [(0x103F1000 + i, b'\xff' * 256) for i in range(0, 0x2000, 256)]     # installation par USB : le journal repart de zero
u = ref
for i, (ad, p) in enumerate(P): u += struct.pack('<8I', 0x0A324655, 0x9E5D5157, 0x2000, ad, 256, i, len(P), 0xE48BFF59) + p.ljust(476, b'\0') + struct.pack('<I', 0x0AB16F30)
open('nanotete_sniffer.uf2', 'wb').write(u)
print('gardien', len(g), 'firmware', len(a), 'total', len(d))
