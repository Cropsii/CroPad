#!/usr/bin/env bash
# Build the PAF headers, import metadata and resource compiler privately.
set -euo pipefail
cd build
checkout() {
    local dir=$1 repo=$2 rev=$3
    if [[ ! -d "$dir/.git" ]]; then git init -q "$dir"; fi
    if [[ "$(git -C "$dir" rev-parse --verify HEAD 2>/dev/null || true)" != "$rev" ]]; then
        git -C "$dir" fetch --depth 1 "https://github.com/$repo.git" "$rev"
        git -C "$dir" checkout -q --detach "$rev"
    fi
}
checkout paf-sdk Princess-of-Sleeping/vitasdk-paf-component 9a68b07aa2d7247a756765bf154f292cda20aed3
checkout paf-headers GrapheneCt/ScePaf-RE b76d6ae00516b107d37e7e8a1a16211e3b729a07
checkout cxml Princess-of-Sleeping/psp2cxml-tool d971a9a9892c122b4edef15d335326b2a551fec4

mkdir -p paf/ScePaf-RE paf/tool
git -C paf-headers archive HEAD include lib | tar -xf - -C paf/ScePaf-RE
(cd paf/ScePaf-RE && patch -s -p2 < ../../paf-sdk/vitasdk_2.patch)
inc=paf/ScePaf-RE/include
mkdir -p "$inc/psp2"
cp paf-sdk/include/map "$inc/paf/std/map"
cp paf-sdk/include/math.h "$inc/paf/math/math.h"
cp paf-sdk/include/paf.h "$inc/psp2/paf.h"

cc -O2 -c paf-sdk/libpaf/emd2yml/src/sha1.c -o paf/sha.o
c++ -std=c++14 -O2 paf-sdk/libpaf/emd2yml/src/main.cpp paf/sha.o -o paf/tool/emd
(cd paf/tool && ./emd > ../imports.yml)
cc -O2 -c cxml/src/cxml/sha1.c -o paf/cxml-sha.o
c++ -std=c++14 -O2 -fshort-wchar cxml/src/*.cpp cxml/src/cxml/*.cpp paf/cxml-sha.o -lz -o paf/cxml
touch paf/ready
