#!/usr/bin/python3 -I
"""SM-T805 / Test33J only. Install does not start the timer or load drivers."""
import hashlib, os, sys, subprocess as sp, time
from pathlib import Path as P
os.environ['PATH']='/usr/sbin:/usr/bin:/sbin:/bin'
os.umask(0o022)
base=P('/usr/local/lib/chagall-test33k')
state=P('/var/lib/chagall-test33k')
marker=state/'pending'
unit=P('/etc/systemd/system/chagall-test33k.service')
timer=unit.with_suffix('.timer')
loader=base/'loader.py'
spi=base/'arizona-spi.ko'
version=base/'version'
audio=P('/lib/modules/6.12.121-chagalllte-v28+/extra/chagall_audio.ko')
cli='/usr/local/bin/chagall-audio'
spi_sha='22b5f9f5fca89a34d038d8f8b2caa7dfe44c87974889d265916eab229a7f3c69'
audio_sha='26618a5efb271caae01b2fedf0b6a79e8c974df3a914c5979e2c0d1c2cdcae9f'
service="""[Unit]
Description=Test33K delayed WM5102 and Chagall audio
ConditionPathExists=/sys/firmware/devicetree/base/soc/spi@12d40000/codec@0
ConditionPathExists=!/var/lib/chagall-test33k/pending
After=local-fs.target systemd-modules-load.service

[Service]
Type=oneshot
RemainAfterExit=yes
ExecCondition=/usr/bin/grep -Fxq -f /usr/local/lib/chagall-test33k/version /proc/version
ExecStart=/usr/bin/python3 -I /usr/local/lib/chagall-test33k/loader.py start
ExecStop=/usr/local/bin/chagall-audio restore-mute
TimeoutStartSec=40s
Restart=no
"""
schedule="""[Unit]
Description=Test33K audio 45 seconds after boot

[Timer]
OnBootSec=45s
AccuracySec=1s
Unit=chagall-test33k.service

[Install]
WantedBy=timers.target
"""
def require(ok,msg):
    if not ok: raise SystemExit(msg)
def run(*a):
    sp.run(a,check=True)
def verify(data,expected):
    require(hashlib.sha256(data).hexdigest()==expected,'Unexpected SHA256, expected '+expected)
def kernel():
    v=P('/proc/version').read_bytes()
    require(b'6.12.121-chagalllte-v28+' in v and b'Dec 14 15:09:08 EET 2026' in v,'Expected Test33J')
    require(b'samsung,chagall-lte' in P('/proc/device-tree/compatible').read_bytes().split(b'\0'),'Wrong device')
    require(P('/sys/bus/spi/devices/spi2.0/modalias').read_text().strip()=='spi:wm5102','Missing spi2.0')
    require(sp.run(['systemctl','is-enabled','chagall-test33i.service'],stdout=sp.PIPE,text=True).stdout.strip()=='disabled','Disable Test33I')
    verify(audio.read_bytes(),audio_sha)
    require(os.access(cli,os.X_OK),'Missing Test33I controller')
    return v
def write(p,b):
    with p.open('xb') as f: f.write(b)
def install(src,check):
    v=kernel()
    b=P(src).read_bytes()
    verify(b,spi_sha)
    for p in (base,state,unit,timer):
        require(not os.path.lexists(p),'Already exists: '+str(p))
    require(sp.run(['modinfo','arizona_spi'],stdout=sp.DEVNULL,stderr=sp.DEVNULL).returncode!=0,'Arizona SPI is in the module search path')
    print('Test33J, Test33H, Arizona SPI and service checks OK')
    if check: return
    files={loader:P(__file__).read_bytes(),spi:b,version:v,unit:service.encode(),timer:schedule.encode()}
    made=[]
    try:
        base.mkdir(parents=True,mode=0o755)
        state.mkdir(mode=0o700)
        for p,data in files.items():
            write(p,data)
            made.append(p)
        run('systemctl','daemon-reload')
        run('systemctl','enable',timer.name)
        os.sync()
    except BaseException:
        if timer in made: sp.run(['systemctl','disable',timer.name])
        for p in reversed(made): p.unlink(missing_ok=True)
        for p in (base,state):
            if p.is_dir() and not any(p.iterdir()): p.rmdir()
        sp.run(['systemctl','daemon-reload'])
        raise
    print('Timer enabled for NEXT boot. Current audio unchanged.')
def wait(label,ready):
    for _ in range(80):
        if ready(): return
        time.sleep(.1)
    raise SystemExit('Timeout: '+label)
def start():
    require(not marker.exists(),'Previous initialization incomplete')
    require(kernel()==version.read_bytes(),'Kernel changed')
    verify(spi.read_bytes(),spi_sha)
    write(marker,(P('/proc/sys/kernel/random/boot_id').read_text()).encode())
    os.sync()
    print('Loading Arizona SPI',flush=True)
    if not P('/sys/module/arizona_spi').exists(): run('insmod',str(spi))
    wait('WM5102 codec',lambda: P('/sys/bus/spi/devices/spi2.0/driver').resolve().name=='arizona' and P('/sys/bus/spi/devices/spi2.0/wm5102-codec/driver').exists())
    print('WM5102 bound, loading Chagall audio',flush=True)
    if not P('/sys/module/chagall_audio').exists(): run('insmod',str(audio))
    wait('Chagall33H',lambda: P('/proc/asound/Chagall33H/pcm0p/sub0/status').exists())
    run(cli,'mute')
    run('udevadm','settle','--timeout=5')
    run(cli,'mute')
    marker.unlink()
    os.sync()
    print('Test33K ready, outputs muted')
def remove():
    require(unit.read_text()==service and timer.read_text()==schedule,'Unit files differ')
    verify(spi.read_bytes(),spi_sha)
    require(loader.read_bytes()==P(__file__).read_bytes(),'Use installed loader.py for removal')
    run('systemctl','disable','--now',timer.name)
    run('systemctl','stop',unit.name)
    for p in (timer,unit,loader,spi,version,marker): p.unlink(missing_ok=True)
    for p in (base,state):
        if not any(p.iterdir()): p.rmdir()
    run('systemctl','daemon-reload')
    print('Removed Test33K. Test33I files and loaded modules retained.')
if __name__=='__main__':
    require(os.geteuid()==0,'Run as root')
    a=sys.argv[1:]
    if len(a)==2 and a[0] in ('check','install'): install(a[1],a[0]=='check')
    elif a==['start']: start()
    elif a==['remove']: remove()
    else: sys.exit('Usage: test33k.py check|install FILE.ko  or  test33k.py remove')
