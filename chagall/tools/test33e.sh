#!/bin/bash
set -euo pipefail
umask 077
card=Chagall33E
setctl() { amixer -q -c "$card" cset "name=$1" "$2"; }
checkctl() { amixer -c "$card" cget "name=$1" | grep -Fx "  : values=$2"; }
wav=$(mktemp --suffix=.wav)
cleanup() {
    rc=$?
    trap - EXIT
    setctl 'HPOUT1 Digital Switch' off,off || rc=1
    setctl 'HPOUT1L Input 1' None || rc=1
    setctl 'HPOUT1R Input 1' None || rc=1
    rm -f "$wav"
    amixer -c "$card" cget 'name=HPOUT1 Digital Switch' || rc=1
    exit "$rc"
}
trap cleanup EXIT
trap 'exit 130' INT TERM HUP
setctl 'HPOUT1 Digital Switch' off,off
checkctl 'HPOUT1 Digital Switch' off,off
setctl 'HPOUT1 Digital Volume' 56,56
checkctl 'HPOUT1 Digital Volume' 56,56
for side in L R; do
    for i in 2 3 4; do setctl "HPOUT1$side Input $i" None; done
    setctl "HPOUT1$side Input 1 Volume" 26
    checkctl "HPOUT1$side Input 1 Volume" 26
done
setctl 'HPOUT1L Input 1' AIF1RX1
setctl 'HPOUT1R Input 1' AIF1RX2
python3 - "$wav" <<'PY'
import math, struct, sys, wave
with wave.open(sys.argv[1],"wb") as w:
    w.setparams((2,2,48000,0,"NONE","NONE"))
    w.writeframes(bytes(96000))
    for channel in [0,1]*2:
        data=bytearray()
        for i in range(48000):
            v=round(2067*min(1,i/2400,(47999-i)/2400)*math.sin(math.tau*(440+220*channel)*i/48000))
            data.extend(struct.pack("<hh",*( (0,v) if channel else (v,0) )))
        w.writeframes(data)
        w.writeframes(bytes(48000))
PY
echo 'Left 440 Hz, right 660 Hz, twice'
setctl 'HPOUT1 Digital Switch' on,on
timeout -k 2s 10s aplay -D hw:Chagall33E,0 "$wav"
