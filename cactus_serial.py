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

def talk(fd):
    saved=termios.tcgetattr(fd)
    try:
        tty.setraw(fd)
        # input stays line-buffered on the host. Output allows printable ASCII only.
        os.write(fd,b'\r')
        while True:
            ready,_,_=select.select([fd,sys.stdin],[],[])
            if fd in ready:
                chunk=os.read(fd,4096)
                if not chunk:break
                sys.stdout.write(''.join(chr(c) for c in chunk if 32<=c<127 or c==10))
                sys.stdout.flush()
            if sys.stdin in ready:
                s=sys.stdin.readline()
                if not s or s.strip()=='exit':break
                if s.strip() not in ('','help','bt','info','screen','display','touch','system','gpu','hw','video','redraw','panoff','panon','home','uirestart','health','input','all','gpu','wifi','drvlog','kmsg','drivers','renderlog','radio','wifistart','wifioff','scan','egltest'):
                    print('help info bt screen input touch system gpu hw video redraw panoff panon home uirestart health wifi radio drvlog kmsg scan wifistart wifioff renderlog drivers egltest all exit');continue
                os.write(fd,s.strip().encode('ascii')+b'\r')
    finally:
        try:termios.tcsetattr(fd,termios.TCSANOW,saved)
        except (termios.error,OSError):pass

def run():
    print('Ожидание USB CactOS до 75 с. Выход — Ctrl+C или exit.',flush=True)
    for _ in range(300):
        devs=list(candidate())
        if len(devs)>1:raise SystemExit('Оставь один CactOS.')
        if devs and Path(devs[0]).exists():
            path=devs[0]
            print('Порт:',path,flush=True)
            fd=os.open(path,os.O_RDWR|os.O_NOCTTY|os.O_NONBLOCK|os.O_NOFOLLOW)
            try:
                os.set_blocking(fd,True)
                talk(fd)
            finally:os.close(fd)
            return
        time.sleep(0.25)
    raise SystemExit('CactOS ACM не найден. Это не подтверждает сбой ядра.')
