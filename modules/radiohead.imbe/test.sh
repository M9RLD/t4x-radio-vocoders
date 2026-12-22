#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-or-later
# test.sh BUILD TOP: the module on this PC, as RadioHead runs it: test audio
# encoded by the module, the 11-byte frames decoded by it, every answer well
# formed, and the speech back at about the level it went in.
set -eu
o=$1
top=$2
x=$o/host/radiohead.imbe/radiohead.imbe
t=$o/test
mkdir -p $t
python3 $top/scripts/testsignal.py $t/in.raw
echo "== p25-imbe"
$o/host/tools/xbench -e $t/p25.air -o $t/p25.raw $x p25-imbe $t/in.raw | tee $t/xbench.out
grep -q "p25-imbe, 11-byte frames" $t/xbench.out
python3 $top/scripts/rms.py $t/in.raw $t/p25.raw
echo "all passed"
