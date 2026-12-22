#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-or-later
# test.sh BUILD TOP: the module on this PC, as RadioHead runs it. xcheck: xombe's frames
# are RadioHead's. Then each codec and setting through xbench: test audio encoded
# by the module, the frames decoded by it, every answer well formed, and the
# speech back at about the level it went in.
set -eu
o=$1
top=$2
x=$o/host/radiohead.xombe/radiohead.xombe
t=$o/test
mkdir -p $t
$o/host/tools/xcheck
python3 $top/scripts/testsignal.py $t/in.raw
for run in "dmr-ambe" "dmr-ambe -s fast=false" "dmr-ambe -s ns=false" "dstar-ambe"; do
    set -- $run
    c=$1; shift
    n=$(echo "$c $*" | tr ' =' '__')
    echo "== $c $*"
    $o/host/tools/xbench "$@" -e $t/$n.air -o $t/$n.raw $x $c $t/in.raw
    python3 $top/scripts/rms.py $t/in.raw $t/$n.raw
done
echo "all passed"
