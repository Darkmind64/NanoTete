#!/bin/sh
# Recupere l'emulateur Theodore (GPL 3, avec ses ROM), l'adapte et compile le TO7/70 virtuel : sh prepare.sh
set -e
cd "$(dirname "$0")"
if [ ! -d theodore ]; then
    git clone -q https://github.com/Zlika/theodore
    git -C theodore checkout -q 68206f580cf64ae22c271f0aed76b79d009b6473
    patch -d theodore -p1 < theodore.patch
fi
mkdir -p inc; echo '#include <stdbool.h>' > inc/boolean.h
gcc -w -O1 -g -Iinc -Itheodore/src -I.. -o emu emu.c stub.c theodore/src/motoemulator.c theodore/src/6809cpu.c theodore/src/video.c ../lfs/lfs.c ../lfs/lfs_util.c -lm
echo "Pret : python3 essai_relais.py"
