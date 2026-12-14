#!/bin/bash
set -euo pipefail
umask 077
card=Chagall33F
setctl() { amixer -q -c "$card" cset "name=$1" "$2"; }
checkctl() { amixer -c "$card" cget "name=$1" | grep -Fx "  : values=$2"; }
wav=$(mktemp --suffix=.wav)
cleanup() {
    rc=$?
    trap - EXIT
    setctl 'Speaker Digital Switch' off,off || rc=1
    setctl 'SPKOUTL Input 1' None || rc=1
    setctl 'SPKOUTR Input 1' None || rc=1
    rm -f "$wav"
    amixer -c "$card" cget 'name=Speaker Digital Switch' || rc=1
    checkctl 'Speaker Digital Switch' off,off || rc=1
    exit "$rc"
}
trap cleanup EXIT
trap 'exit 130' INT TERM HUP
setctl 'Speaker Digital Switch' off,off
checkctl 'Speaker Digital Switch' off,off
setctl 'Speaker Digital Volume' 56,56
checkctl 'Speaker Digital Volume' 56,56
for side in L R; do
    for i in 2 3 4; do setctl "SPKOUT$side Input $i" None; done
    setctl "SPKOUT$side Input 1 Volume" 26
    checkctl "SPKOUT$side Input 1 Volume" 26
done
setctl 'SPKOUTL Input 1' AIF1RX1
setctl 'SPKOUTR Input 1' AIF1RX2
python3 - "$wav" <<'PY'
import math, struct, sys, wave
with wave.open(sys.argv[1],"wb") as w:
    w.setparams((2,2,48000,0,"NONE","NONE"))
    w.writeframes(bytes(96000))
    for channel in [0,1]*2:
        data=bytearray()
        for i in range(48000):
            v=round(2067*min(1,i/2400,(47999-i)/2400)*math.sin(math.tau*(660+220*channel)*i/48000))
            data.extend(struct.pack("<hh",*( (0,v) if channel else (v,0) )))
        w.writeframes(data)
        w.writeframes(bytes(48000))
PY
echo 'Left 660 Hz, right 880 Hz, twice'
pcm=/proc/asound/Chagall33F/pcm0p/sub0/status
[[ -r "$pcm" ]] || pcm=/proc/asound/card0/pcm0p/sub0/status
grep -qx closed "$pcm" || { echo "PCM busy or missing"; exit 1; }
grep -Ei 'Underclocked|Thermal|CLKGEN' /proc/interrupts || true
setctl 'Speaker Digital Switch' on,on
timeout -k 2s 10s aplay -D hw:Chagall33F,0 "$wav" &
pid=$!
seen=0
for i in {1..100}; do
    if grep -q RUNNING "$pcm"; then
        seen=1
        sleep 0.3
        cat "$pcm" || true
        find /sys/kernel/debug/asoc/Chagall33F -path '*/dapm/*' -type f -exec grep -h -m1 ': On' {} + | grep -Ei 'SPK|Speaker|OUT4|AIF1|SYSCLK|ASRC' || true
        break
    fi
    kill -0 "$pid" 2>/dev/null || break
    sleep 0.05
done
wait "$pid"
setctl 'Speaker Digital Switch' off,off
grep -Ei 'Underclocked|Thermal|CLKGEN' /proc/interrupts || true
[[ $seen == 1 ]] || { echo "RUNNING not observed"; exit 1; }
