#!/bin/bash
# Builds KvCMoonMods.3gx: Alolan CTRPluginFramework 0.1.2 (GPL-3.0) by biometrix76 plus kvc.patch.
# Runs in the container pablomk7/libctrpf:0.8.0. Also builds the original, to compare with its release.
set -e
HERE=$(cd "$(dirname "$0")" && pwd); W=$(mktemp -d); mkdir -p "$HERE/out"
git clone -q https://github.com/biometrix76/AlolanCTRPluginFramework "$W/a"
cd "$W/a"; git -c advice.detachedHead=false checkout -q a8883e0b33584c71c3504fd6038c1b3dee3eb43e
make TOOL=3gxtool; mv AlolanCTRPluginFramework.3gx "$HERE/out/original-rebuilt.3gx"
git apply "$HERE/kvc.patch"
make clean; make TOOL=3gxtool; mv AlolanCTRPluginFramework.3gx "$HERE/out/KvCMoonMods.3gx"
# the same with the newer CTRPluginFramework 0.8.0 of the container
sed -i '1i #include <algorithm>\n#include <cmath>\n#include <map>\n#include <string>\n#include <vector>\nusing namespace std;' Includes/*.hpp
sed -i 's/gnu++11/gnu++17/' Makefile
make clean; make -k TOOL=3gxtool CTRPFLIB="$DEVKITPRO/libctrpf" && mv AlolanCTRPluginFramework.3gx "$HERE/out/KvCMoonMods-ctrpf080.3gx" || echo "0.8.0 DOES NOT BUILD"
cp AlolanCTRPluginFramework.elf "$HERE/out/KvCMoonMods.elf" 2>/dev/null || true
sha256sum "$HERE"/out/*
