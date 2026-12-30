#!/bin/bash
# build and run every *_test.cc; SAN=1 adds address/UB sanitizers
fl="-std=c++17 -O1 -I. -Istub -I.."
[ "$SAN" = 1 ] && fl="$fl -g -fsanitize=address,undefined -fno-sanitize-recover=undefined"
fail=0
for f in *_test.cc; do
  b=/tmp/t_${f%.cc}
  if ! g++ $fl $f -o $b 2>/tmp/err_${f%.cc}.txt; then echo "BUILD FAIL $f"; head -5 /tmp/err_${f%.cc}.txt; fail=1; continue; fi
  if out=$($b 2>&1); then echo "ok   $f: $(echo "$out" | tail -1)"; else echo "FAIL $f"; echo "$out" | tail -8; fail=1; fi
done
exit $fail
