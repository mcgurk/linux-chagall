#!/usr/bin/python3 -I
"""SM-T805 Test33I installer. Keep this file for removal."""
import os,sys,hashlib,subprocess as sp
from pathlib import Path
os.environ['PATH']='/usr/sbin:/usr/bin:/sbin:/bin'
os.umask(0o022)
K='6.12.121-chagalllte-v28+'
SHA='26618a5efb271caae01b2fedf0b6a79e8c974df3a914c5979e2c0d1c2cdcae9f'
UNIT='chagall-test33i.service'
MOD='/lib/modules/'+K+'/extra/chagall_audio.ko'
CLI='/usr/local/bin/chagall-audio'
VER='/etc/chagall-test33i.version'
CONF='/etc/asound.conf'
DROP='/etc/systemd/system/alsa-restore.service.d/90-chagall-test33i.conf'
CONTROLLER=r'''#!/usr/bin/python3 -I
import os, sys, subprocess as sp, fcntl, json, tempfile
from pathlib import Path
os.environ['LC_ALL']='C'
card='Chagall33H'
routes={'speaker':('Speakers','Speaker','SPKOUT',112), 'headphones':('Headphones','HPOUT1','HPOUT1',64)}
cmd=sys.argv[1:] or ['status']
if cmd==['restore-mute']:
    if not Path('/proc/asound/'+card).exists(): sys.exit()
    cmd=['mute']
if cmd[0] not in [*routes,'mute','status','volume'] or (cmd[0]=='volume' and (len(cmd)!=2 or not cmd[1].isdigit() or len(cmd[1])>3 or int(cmd[1])>100)) or (cmd[0]!='volume' and len(cmd)!=1):
    sys.exit('Usage: chagall-audio speaker | headphones | mute | volume 0..100 | status')
lock=open(__file__,'rb')
fcntl.flock(lock,fcntl.LOCK_EX)
def call(*args):
    opts=['-c',card]
    if args[0]=='-q': opts.insert(0,'-q'); args=args[1:]
    return sp.check_output(['/usr/bin/amixer',*opts,*args],text=True)
def get(k):
    return next(x.split('=',1)[1] for x in call('cget','name='+k).splitlines() if x.strip().startswith(': values='))
def put(k,v):
    call('-q','cset','name='+k,v)
    if get(k)!=v: raise RuntimeError(k+' readback failed')
def mute():
    errors=[]
    for k,v in [('Speaker Digital Switch','off,off'),('HPOUT1 Digital Switch','off,off'),('Speakers Switch','off'),('Headphones Switch','off')]:
        try: put(k,v)
        except Exception as ex: errors.append(str(ex))
    if errors: raise RuntimeError('Mute incomplete: '+str(errors))
if cmd==['mute']:
    mute()
    print('Muted')
    sys.exit()
path=Path.home()/'.local/state/chagall-audio/volume.json'
values={'speaker':50,'headphones':50}
if path.exists():
    saved=json.loads(path.read_text())
    for k in values:
        if type(saved[k]) is not int or not 1<=saved[k]<=100: sys.exit('Invalid '+str(path))
        values[k]=saved[k]
def level(k):
    return routes[k][3]-64+round(64*values[k]/100)
def active():
    return [k for k,(pin,d,_,_) in routes.items() if get(pin+' Switch')=='on']
if cmd==['status']:
    for k,(pin,d,_,_) in routes.items():
        print(k,'pin='+get(pin+' Switch'),'digital='+get(d+' Digital Switch'),'raw='+get(d+' Digital Volume'),'saved='+str(values[k])+'%')
    print(Path('/proc/asound/'+card+'/pcm0p/sub0/status').read_text().strip())
    sys.exit()
try:
    if cmd[0]=='volume':
        if int(cmd[1])==0:
            mute()
            print('Muted, previous levels retained')
            sys.exit()
        a=active()
        if len(a)!=1: raise RuntimeError('Select one output first')
        k=a[0]
        values[k]=int(cmd[1])
    else:
        k=cmd[0]
        mute()
    pin,d,dest,_=routes[k]
    vol=level(k)
    put(d+' Digital Volume',f'{vol},{vol}')
    if cmd[0]=='volume':
        path.parent.mkdir(parents=True,exist_ok=True,mode=0o700)
        with tempfile.NamedTemporaryFile('w',dir=path.parent,delete=False) as f:
            json.dump(values,f)
        os.replace(f.name,path)
    else:
        for side,source in [('L','AIF1RX1'),('R','AIF1RX2')]:
            key=dest+side+' Input '
            for i in '234': call('-q','cset','name='+key+i,'None')
            put(key+'1 Volume','26')
            call('-q','cset','name='+key+'1',source)
        put(pin+' Switch','on')
        put(d+' Digital Switch','on,on')
    print(k,str(values[k])+'%', 'digital',vol/2-64,'dB, mixer -6 dB')
except (Exception,KeyboardInterrupt):
    mute()
    raise
'''
ALSACONF=r'''pcm.chagall_mix {
    type dmix
    ipc_key 335428
    ipc_key_add_uid true
    ipc_perm 0600
    slave {
        pcm "hw:Chagall33H,0"
        rate 48000
        format S16_LE
        channels 2
        period_time 0
        period_size 1024
        buffer_size 8192
    }
    bindings { 0 0 1 1 }
}
pcm.chagall_direct {
    type plug
    slave {
        pcm "hw:Chagall33H,0"
        rate 48000
        channels 2
        format S16_LE
    }
}
pcm.!default {
    type plug
    slave.pcm "chagall_mix"
}
ctl.!default {
    type hw
    card "Chagall33H"
}
'''
SERVICE=r'''[Unit]
Description=SM-T805 Test33H muted audio
ConditionPathExists=/sys/firmware/devicetree/base/soc/spi@12d40000/codec@0
After=systemd-modules-load.service alsa-restore.service
Before=display-manager.service

[Service]
Type=oneshot
RemainAfterExit=yes
ExecCondition=/usr/bin/grep -Fxq -f /etc/chagall-test33i.version /proc/version
ExecStartPre=/usr/sbin/modprobe chagall_audio
ExecStart=/usr/local/bin/chagall-audio mute
ExecStop=/usr/local/bin/chagall-audio restore-mute
Restart=on-failure
RestartSec=3s

[Install]
WantedBy=multi-user.target
'''
FILES={CLI:CONTROLLER,CONF:ALSACONF,'/etc/systemd/system/'+UNIT:SERVICE,DROP:'[Service]\nExecStartPost=/usr/local/bin/chagall-audio restore-mute\n'}
def run(*a): sp.run(a,check=True)
def digest(b): return hashlib.sha256(b).hexdigest()
def closed():
    p=Path('/proc/asound/Chagall33H/pcm0p/sub0/status')
    if p.exists() and p.read_text().strip()!='closed': sys.exit('Stop playback first')
def reload():
    run('depmod','-a',K)
    run('systemctl','daemon-reload')
def check():
    if os.uname().release!=K or b'samsung,chagall-lte' not in Path('/proc/device-tree/compatible').read_bytes().split(b'\0'): sys.exit('Wrong device or release')
    if not Path('/proc/asound/Chagall33H').exists(): sys.exit('Load the tested Test33H module first')
    if 'Dec 14 10:31:53 EET 2026' not in Path('/proc/version').read_text(): sys.exit('Expected Test33B kernel build')
    closed()
    for name in ['Speakers Switch','Headphones Switch','Speaker Digital Switch','HPOUT1 Digital Switch']:
        run('amixer','-c','Chagall33H','cget','name='+name)
    run('runuser','-u',os.environ.get('CHAGALL_USER','kurkku'),'--','sh','-ec','test -r /dev/snd/controlC0 && test -w /dev/snd/controlC0 && test -w /dev/snd/pcmC0D0p')
    run('runuser','-u',os.environ.get('CHAGALL_USER','kurkku'),'--','amixer','-q','-c','Chagall33H','cset','name=Speaker Digital Switch','off,off')
    print('Access OK')
def main():
    if os.geteuid(): sys.exit('Run as root')
    args=sys.argv[1:]
    direct=ALSACONF.replace('slave.pcm "chagall_mix"', 'slave.pcm "chagall_direct"')
    if args==['remove']:
        if Path(CONF).is_file() and Path(CONF).read_text()==direct: FILES[CONF]=direct
        closed()
        for name,val in FILES.items():
            p=Path(name)
            if p.is_symlink() or not p.is_file() or p.read_bytes()!=val.encode(): sys.exit('Changed or missing file: '+name)
        if digest(Path(MOD).read_bytes())!=SHA or not Path(VER).is_file(): sys.exit('Check installed module/version')
        run('systemctl','disable','--now',UNIT)
        run(CLI,'restore-mute')
        for name in [*FILES,VER,MOD]: Path(name).unlink()
        reload()
        print('Removed. Loaded module and user volume preferences retained.')
        return
    if args==['check']: check(); return
    if len(args)!=2 or args[0] not in ('install','install-direct'): sys.exit('Usage: test33i.py check | install FILE.ko | remove')
    if args[0]=='install-direct' or not Path('/proc/sysvipc/shm').exists():
        print('Using single-client playback')
        FILES[CONF]=direct
    module=Path(args[1]).read_bytes()
    if digest(module)!=SHA: sys.exit('Unexpected module SHA256')
    check()
    files={**{n:v.encode() for n,v in FILES.items()},VER:Path('/proc/version').read_bytes(),MOD:module}
    for n in files:
        if os.path.lexists(n): sys.exit('Will not overwrite '+n)
    if sp.run(['systemctl','is-enabled','--quiet',UNIT]).returncode==0: sys.exit('Already enabled')
    created=[]
    try:
        for n,b in files.items():
            p=Path(n)
            p.parent.mkdir(parents=True,exist_ok=True)
            with p.open('xb') as f:
                created.append(p)
                f.write(b)
            p.chmod(0o755 if n==CLI else 0o644)
        reload()
        run('modprobe','-n','-v','chagall_audio')
        run(CLI,'mute')
        run('systemctl','enable','--now',UNIT)
        run('systemctl','is-active','--quiet',UNIT)
        run('runuser','-u',os.environ.get('CHAGALL_USER','kurkku'),'--',CLI,'status')
        print('Installed. Test playback before reboot.')
    except BaseException:
        sp.run(['systemctl','disable','--now',UNIT])
        for p in reversed(created): p.unlink(missing_ok=True)
        reload()
        raise
main()
