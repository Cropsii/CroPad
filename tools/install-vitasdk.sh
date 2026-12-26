#!/usr/bin/env bash
# Install the VitaSDK snapshot used for CroPad 1.4.1, and taiHEN import stubs.
set -euo pipefail
: "${VITASDK:?Set VITASDK to the installation directory}"
sdk_url=https://github.com/vitasdk/autobuilds/releases/download/sdk-vita_softfp-snapshot-20261220.1025.1/vitasdk-x86_64-linux-gnu-2026-12-20_21-58-45.tar.bz2
taihen_url=https://github.com/yifanlu/taiHEN/releases/download/v0.11/taihen.tar.gz
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
curl --fail --location --retry 3 "$sdk_url" -o "$tmp/sdk.tar.bz2"
printf '%s  %s\n' e72dc7a49265582c3d641cbcb3e0972c5038e0a21236bcbd2a63ac4b3604be75 "$tmp/sdk.tar.bz2" | sha256sum -c -
mkdir -p "$VITASDK"
tar -xjf "$tmp/sdk.tar.bz2" --strip-components=1 -C "$VITASDK"
curl --fail --location --retry 3 "$taihen_url" -o "$tmp/taihen.tar.gz"
printf '%s  %s\n' 6a7d4592b983292e8b8c53c624fa800e33ff69fe06c9d267cafc33d0ded4d2a9 "$tmp/taihen.tar.gz" | sha256sum -c -
tar -xzf "$tmp/taihen.tar.gz" -C "$VITASDK/arm-vita-eabi"
test -f "$VITASDK/arm-vita-eabi/lib/libtaihenForKernel_stub.a"
"$VITASDK/bin/arm-vita-eabi-gcc" --version
