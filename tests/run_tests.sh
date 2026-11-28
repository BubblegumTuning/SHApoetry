#!/bin/sh
# Regression + checker negative tests. Run from repo root; binary via $HDJ
# (default ./hdj), set by ctest to the CMake-built executable.
set -u
HDJ=${HDJ:-./hdj}
fail=0
while read -r h want; do
  case "$h" in ''|\#*) continue;; esac
  got=$("$HDJ" "$h" | sha256sum | cut -d' ' -f1)
  [ "$got" = "$want" ] || { echo "REGRESSION $h"; fail=1; }
done < tests/regression.txt
# checker must reject broken poems (cat 20 = 下平聲六麻, qiyan skeleton 3)
G1=遮莫江頭柳色遮 G2=日濃鶯睡一枝斜 G3=樓臺深鎖無人到 G4=落盡春風第一花
"$HDJ" --check 7 3 20 $G1 $G2 $G3 $G4 >/dev/null || { echo "checker rejected a valid poem"; fail=1; }
neg() { if "$HDJ" --check "$@" >/dev/null; then echo "checker accepted bad poem: $*"; fail=1; fi; }
neg 7 3 20 $G1 $G2 $G4 $G3          # swapped lines: nian/dui/rhyme broken
neg 7 3 21 $G1 $G2 $G3 $G4          # wrong rhyme category
neg 7 1 20 $G1 $G2 $G3 $G4          # wrong skeleton
neg 5 3 20 $G1 $G2 $G3 $G4          # wrong length
neg 7 3 20 $G1 $G2 $G3 $G2          # duplicate line / rhyme char
neg 7 3 20 $G1 $G2 樓閣深鎖無人到 $G4  # strict position-2 tone wrong
neg 7 3 20 $G1 $G2 $G3 落盡春風第一霞x
[ $fail = 0 ] && echo "ALL TESTS PASSED"
exit $fail
