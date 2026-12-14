#!/usr/bin/python3 -I
"""Test33L -> M. Only the installed loader changes. No service restart."""
import os, sys, tempfile, hashlib, subprocess
from pathlib import Path

loader = Path('/usr/local/lib/chagall-test33k/loader.py')
backup = loader.with_name('loader.py.before-33m')
pending = Path('/var/lib/chagall-test33k/pending')
expected = '7508ab9263b7669db81adbbd89393387d69e29e954667ddfa9b3b84ed38e45b7'

def check(ok, msg):
    if not ok:
        raise SystemExit(msg)

def updated(data):
    check(hashlib.sha256(data).hexdigest() == expected, 'Unexpected Test33K loader')
    text = data.decode()
    head, rest = text.split('def start():\n')
    body, tail = rest.split('def remove():')
    lines = body.splitlines()
    out = [head, '''
def sync_state_directory():
    fd = os.open(state, os.O_RDONLY | os.O_DIRECTORY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)

def start():
    begin = last = time.monotonic_ns()
    timings = []
    def mark(name):
        nonlocal last
        now = time.monotonic_ns()
        timings.append(f'{name}={(now-last)/1e6:.2f}')
        last = now
    try:
''']
    stages = {2:'checks',6:'spi_insert',7:'codec_bound',9:'audio_insert',
              10:'pcm_ready',11:'mute1',12:'udev_settle',13:'mute2'}
    for n,line in enumerate(lines):
        if n == 3:
            out.append("""        with marker.open('xb') as f:
            f.write(P('/proc/sys/kernel/random/boot_id').read_bytes())
            f.flush()
            mark('marker_write')
            os.fsync(f.fileno())
            mark('file_fsync')
        sync_state_directory()
        mark('dir_create_fsync')
""")
        elif n == 4:
            continue
        elif n == 15:
            out.append("        sync_state_directory()\n        mark('dir_delete_fsync')\n")
        else:
            out.append('    ' + line.replace('Test33K ready','Test33M ready') + '\n')
            if n in stages:
                out.append(f"        mark('{stages[n]}')\n")
    out.append("""    finally:
        print('TEST33M ms', *timings, f'total={(time.monotonic_ns()-begin)/1e6:.2f}', flush=True)

def remove():""" + tail)
    result = ''.join(out).encode()
    compile(result, str(loader), 'exec')
    return result

def replace(data):
    fd = os.open(loader.parent, os.O_RDONLY | os.O_DIRECTORY)
    try:
        with tempfile.NamedTemporaryFile(dir=loader.parent,delete=False) as f:
            tmp = Path(f.name)
            f.write(data)
            f.flush()
            os.fchmod(f.fileno(),0o644)
            os.fsync(f.fileno())
        os.replace(tmp,loader)
        os.fsync(fd)
    finally:
        os.close(fd)
        if 'tmp' in locals():
            tmp.unlink(missing_ok=True)

def main(action):
    check(os.geteuid()==0,'Run as root')
    check(action in ('check','install','rollback'),'Usage: test33m.py check|install|rollback')
    check(not os.path.lexists(pending),'Pending marker present. Inspect boot log first.')
    check(not loader.is_symlink() and loader.stat().st_uid==0,'Unexpected loader owner or link')
    current = loader.read_bytes()
    if action=='rollback':
        original = backup.read_bytes()
        check(current==updated(original),'Modified loader. Rollback stopped.')
        replace(original)
        print('Test33L restored for next boot')
        return
    new = updated(current)
    check(Path('/etc/systemd/system/chagall-test33k.service.d/33l.conf').is_file(),'Missing Test33L')
    check(loader.with_name('version').read_bytes()==Path('/proc/version').read_bytes(),'Kernel mismatch')
    for verb,name,wanted in [('is-enabled','timer','disabled'),('is-enabled','service','enabled'),
                             ('is-active','service','active')]:
        proc = subprocess.run(['systemctl',verb,'chagall-test33k.'+name],capture_output=True,text=True)
        check(proc.stdout.strip()==wanted, f'Expected {name} {wanted}')
    if os.path.lexists(backup):
        check(not backup.is_symlink() and backup.read_bytes()==current,'Unexpected backup')
    print('Test33L checks OK')
    if action=='install':
        if not backup.exists():
            os.link(loader,backup)
            fd = os.open(loader.parent,os.O_RDONLY|os.O_DIRECTORY)
            try: os.fsync(fd)
            finally: os.close(fd)
        replace(new)
        print('Test33M installed for next boot. Backup:',backup)
if __name__=='__main__':
    main(sys.argv[1] if len(sys.argv)==2 else '')
