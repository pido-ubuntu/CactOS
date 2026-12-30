"""Small Linux terminal restricted to the CactOS diagnostic ACM device."""
import os, termios, tty, sys, select, time
from pathlib import Path

def candidate():
    for path in sorted(Path('/sys/class/tty').glob('ttyACM*')):
        for p in path.resolve().parents:
            try:
                if ((p/'product').read_text().strip()=='CactOS diagnostics' and
                    (p/'manufacturer').read_text().strip()=='CactOS Lab' and
                    (p/'idVendor').read_text().strip()=='0525' and
                    (p/'idProduct').read_text().strip()=='a4a7'):
                    yield '/dev/'+path.name
                    break
            except OSError:pass

import re, subprocess, shutil, tempfile, fcntl

def clean(raw):
    s=''.join(chr(c) for c in raw if 32<=c<127 or c==10)
    s=re.sub(r'(?im)^.*(?:\bssid\b|\bpsk\b|passphrase|password|identity=|\bpassword\b).*$', '[hidden]',s)
    s=re.sub(r'(?im)^(-?\d+ dBm) .+$',r'\1 [network]',s)
    s=re.sub(r'(?m)^Wi-Fi (IPv4|Connecting|Checking|Reconnecting|DHCP) .*$',r'Wi-Fi \1 [hidden]',s)
    s=re.sub(r'(?i)\b(?:[a-f0-9]{2}[:-]){5}[a-f0-9]{2}\b','[MAC]',s)
    return re.sub(r'\b(?:\d{1,3}\.){3}\d{1,3}\b','[IP]',s)

def collect(fd,out):
    saved=termios.tcgetattr(fd)
    try:
        tty.setraw(fd)
        termios.tcflush(fd,termios.TCIFLUSH)
        for cmd in ['sync','drvlog','wifi','renderlog','radio','system','video','gpu']:
            print(cmd,flush=True)
            out.write('\n--- '+cmd+' ---\n')
            os.write(fd,b'\x03' if cmd=='sync' else cmd.encode()+b'\r')
            end=time.monotonic()+8
            b=bytearray()
            try:
                while time.monotonic()<end:
                    if not select.select([fd],[],[],0.18)[0]:
                        if b.endswith(b'cactus> '):break
                        continue
                    data=os.read(fd,8192)
                    if not data:raise OSError('USB отключился')
                    b.extend(data)
                    if len(b)>100000:break
            finally:
                out.write(clean(b).replace('cactus> ','').strip()+'\n')
                out.flush()
            if not b.endswith(b'cactus> '):
                out.write('[timeout]\n')
                print('Нет ответа на',cmd)
                if cmd!='sync':break
    finally:
        try:termios.tcsetattr(fd,termios.TCSANOW,saved)
        except (termios.error,OSError):pass

def libs(out):
    img=Path('cactos-fb0917/system.img')
    debug=shutil.which('debugfs',path=os.environ.get('PATH','')+':/usr/sbin:/sbin')
    if not img.is_file() or not debug or os.geteuid()==0:return
    out.write('\n--- local system.img (may differ from phone) ---\n')
    for lib,marker in [('libutils',b'sp_report_stack_pointer'),('libbase',b'ShouldLog'),('libhidlmemory',b'mapMemory')]:
        p=subprocess.run([debug,'-R','cat /gpu64/'+lib+'.so',str(img)],capture_output=True,timeout=5)
        out.write(lib+' '+('missing' if not p.stdout.startswith(b'\x7fELF') else 'marker found' if marker in p.stdout else 'marker missing')+'\n')

def main():
    print('Ищу USB CactOS. Закрой console, web и apk на ПК.',flush=True)
    for _ in range(60):
        devs=list(candidate())
        if devs:break
        time.sleep(.25)
    if len(devs)!=1:raise SystemExit('Нужен один Redmi с запущенной КактОС и USB-кабелем передачи данных.')
    dev=devs[0]
    try:fd=os.open(dev,os.O_RDWR|os.O_NOCTTY|os.O_NONBLOCK|os.O_NOFOLLOW)
    except PermissionError:
        raise SystemExit('Нет доступа. Выполни в этом терминале и повтори запуск:\nsudo setfacl -m "u:$(id -un):rw" '+dev)
    try:
        fcntl.flock(fd,fcntl.LOCK_EX|fcntl.LOCK_NB)
        with tempfile.NamedTemporaryFile(mode='w',prefix='CactOS-log-',suffix='.txt',dir='.',delete=False) as out:
            print('Файл:',out.name,flush=True)
            try:collect(fd,out)
            except OSError as e:print(e)
            try:libs(out)
            except (OSError,subprocess.TimeoutExpired):pass
    finally:os.close(fd)
if __name__=='__main__':main()
