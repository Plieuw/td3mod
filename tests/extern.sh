#!/bin/sh
# Haalt de emulator en testgegevens op (vaste versies). Niet meegeleverd in deze repo.
set -eu
get() { mkdir -p "extern/$1"; cd "extern/$1"; git init -q; git fetch -q --depth 1 "https://github.com/garyburton/$1" "$2"; git checkout -q FETCH_HEAD; cd ../..; }
get td3-re 19b9db7ded981541e2b85cc7a31fe1fe742c07bd
get td3-base 17e774f65f79064fb59cdf1d2057b8bb3a25feba
