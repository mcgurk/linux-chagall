#!/bin/bash
# Test33H. Run as the local desktop user with ALSA permissions.
set -euo pipefail
umask 077
export LC_ALL=C
card=Chagall33H
mode=${1:-status}
output=${2:-}
work=
mix() { amixer -q -c "$card" cset "name=$1" "$2"; }
check() {
    amixer -c "$card" cget "name=$1" | grep -Fx "  : values=$2" ||
        { echo "Unexpected value: $1 (expected $2)" >&2; return 1; }
}
status() {
    for name in 'Speakers Switch' 'Headphones Switch' 'Speaker Digital Switch' 'HPOUT1 Digital Switch' 'Speaker Digital Volume' 'HPOUT1 Digital Volume'; do
        amixer -c "$card" cget "name=$name" || return 1
    done
    cat "/proc/asound/$card/pcm0p/sub0/status"
}
off() {
    local fail=0
    mix 'Speaker Digital Switch' off,off || fail=1
    mix 'HPOUT1 Digital Switch' off,off || fail=1
    mix 'Speakers Switch' off || fail=1
    mix 'Headphones Switch' off || fail=1
    check 'Speaker Digital Switch' off,off || fail=1
    check 'HPOUT1 Digital Switch' off,off || fail=1
    check 'Speakers Switch' off || fail=1
    check 'Headphones Switch' off || fail=1
    return "$fail"
}
cleanup() {
    rc=$?
    trap - EXIT
    trap '' INT TERM HUP
    off || { echo 'Mute failed, check mixer!' >&2; rc=1; }
    if [[ -n "$work" ]]; then rm -rf -- "$work"; fi
    exit "$rc"
}
case "$mode" in
    status) status; exit ;;
    off) off; exit ;;
    test|radio|run) ;;
    *) echo 'Usage: test33h.sh status | off | {test|radio|run} {spk|hp} [command ...]' >&2; exit 2 ;;
esac
case "$output" in
    spk) pin=Speakers; digital=Speaker; dest=SPKOUT; vol=80; peak=4125
         if [[ $mode == test ]]; then vol=104; fi ;;
    hp) pin=Headphones; digital=HPOUT1; dest=HPOUT1; vol=32; peak=2067
        if [[ $mode == test ]]; then vol=56; fi ;;
    *) echo 'Select spk or hp' >&2; exit 2 ;;
esac
shift 2
if [[ $mode == run && $# == 0 ]]; then echo 'Missing playback command' >&2; exit 2; fi
exec 9<"$0"
flock -n 9 || { echo 'Test33H already running' >&2; exit 1; }
grep -qx closed "/proc/asound/$card/pcm0p/sub0/status" || { echo 'PCM missing or busy' >&2; exit 1; }
trap cleanup EXIT
trap 'exit 130' INT TERM HUP
off
work=$(mktemp -d)
cat > "$work/alsa.conf" <<'CONF'
</usr/share/alsa/alsa.conf>
pcm.!default {
    type plug
    slave {
        pcm "hw:Chagall33H,0"
        rate 48000
        channels 2
        format S16_LE
    }
}
ctl.!default {
    type hw
    card "Chagall33H"
}
CONF
if [[ $mode == test ]]; then
    python3 - "$work/test.wav" "$peak" <<'PY'
import math, struct, sys, wave
with wave.open(sys.argv[1],"wb") as w:
    rate=44100
    w.setparams((2,2,rate,0,"NONE","NONE"))
    w.writeframes(bytes(rate*2))
    peak=int(sys.argv[2])
    for ch in [0,1]*2:
        data=bytearray()
        for i in range(rate):
            v=round(peak*min(1,i/2205,(rate-1-i)/2205)*math.sin(math.tau*(660+220*ch)*i/rate))
            data.extend(struct.pack("<hh",v* (1-ch),v*ch))
        w.writeframes(data)
        w.writeframes(bytes(rate))
PY
fi
mix "$digital Digital Volume" "$vol,$vol"
check "$digital Digital Volume" "$vol,$vol"
for side in L R; do
    for i in 2 3 4; do mix "$dest$side Input $i" None; done
    mix "$dest$side Input 1 Volume" 26
    check "$dest$side Input 1 Volume" 26
done
mix "${dest}L Input 1" AIF1RX1
mix "${dest}R Input 1" AIF1RX2
mix "$pin Switch" on
check "$pin Switch" on
mix "$digital Digital Switch" on,on
check "$digital Digital Switch" on,on
echo "Test33H $pin (raw $vol)"
export ALSA_CONFIG_PATH="$work/alsa.conf"
case "$mode" in
    test) echo '44100 Hz stereo -> 48000 Hz, left 660 Hz, right 880 Hz, twice'
          timeout -k 2s 12s aplay -v -D default "$work/test.wav" ;;
    radio) mpg123 -o alsa -a default http://relay1.slayradio.org:8000 ;;
    run) "$@" ;;
esac
