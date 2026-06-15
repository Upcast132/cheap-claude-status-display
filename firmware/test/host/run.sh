#!/usr/bin/env bash
set -e
cd "$(dirname "$0")"
shopt -s nullglob
SRC=../../src
INC="-I $SRC -I lib -std=c++17 -O0 -g"
found=0
for t in test_*.cpp; do
  found=1
  base="${t%.cpp}"
  mod="$SRC/${base#test_}.cpp"
  g++ $INC "$t" $( [ -f "$mod" ] && echo "$mod" ) -o "/tmp/$base" && "/tmp/$base"
done
[ "$found" = 1 ] && echo "Todos los tests de host pasaron." || echo "No hay tests aún."
