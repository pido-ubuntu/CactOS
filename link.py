"""Explicit USB display session. Chromium or a temporary Android emulator on Linux."""
from contextlib import contextmanager
import io,os,re,sys,time,select,tty,termios,tempfile,shutil,subprocess
from pathlib import Path
from urllib.parse import urlsplit
from cactus_serial import candidate
from cactus_boot import need
def decode(s):
    if s in ('back','up','down'):return (s,)
    m=re.fullmatch(r'tap (\d{1,3}) (\d{1,3}) (\d{1,3}) (\d{1,3})',s)
    if m:
        x,y,a,b=map(int,m.groups())
        if max(x,a)<320 and max(y,b)<528:return ('tap',x,y,a,b)
    return ('idle',)
def picture(data):
    from PIL import Image
    with Image.open(io.BytesIO(data)) as im:
        size=im.size
        return im.convert('RGB').resize((320,528),Image.Resampling.BILINEAR).tobytes(),size
def urlok(url):
    u=urlsplit(url)
    return u.scheme=='https' and u.hostname and not u.username and not u.password
@contextmanager
def web(url):
    need(urlok(url),'Укажи https:// адрес.')
    from playwright.sync_api import sync_playwright,TimeoutError as BrowserTimeout
    with sync_playwright() as api:
        browser=api.chromium.launch(headless=True,chromium_sandbox=True)
        ctx=browser.new_context(viewport={'width':320,'height':528},accept_downloads=False,service_workers='block')
        ctx.route('**/*',lambda r:r.continue_() if urlok(r.request.url) else r.abort())
        page=ctx.new_page()
        page.set_default_timeout(4000)
        page.goto(url,wait_until='commit',timeout=20000)
        def frame(g):
            try:
                if g[0]=='back':page.go_back(wait_until='commit')
                elif g[0] in ('up','down'):page.mouse.wheel(0,-390 if g[0]=='up' else 390)
                elif g[0]=='tap':
                    _,x,y,a,b=g
                    page.mouse.move(x,y)
                    if abs(y-b)>14:page.mouse.wheel(0,y-b)
                    else:page.mouse.click(x,y)
                if sys.stdin.isatty() and select.select([sys.stdin],[],[],0)[0]:
                    text=sys.stdin.readline().strip()
                    if urlok(text):page.goto(text,wait_until='commit')
                    elif text:
                        page.keyboard.insert_text(text[:400]);page.keyboard.press('Enter')
            except BrowserTimeout:pass
            return picture(page.screenshot(type='png',timeout=5000))[0]
        try:yield frame
        finally:browser.close()
def tool(name):
    p=shutil.which(name);need(p,'Добавь в PATH Android SDK: '+name);return p
@contextmanager
def apk(filename,avd):
    path=Path(filename).resolve()
    need(path.is_file() and path.suffix.lower()=='.apk','Ожидается локальный .apk')
    emu,adb,aapt=map(tool,['emulator','adb','aapt'])
    need(re.fullmatch('[a-zA-Z0-9_.-]+',avd) and avd in subprocess.check_output([emu,'-list-avds'],text=True).split(),'Нет такого AVD.')
    info=subprocess.check_output([aapt,'dump','badging',str(path)],text=True,timeout=30)
    app=re.search(r"^package: name='([a-zA-Z0-9_.]+)'",info,re.M)
    need(app,'Не читается AndroidManifest.')
    port='5582';sid='emulator-'+port
    need(sid not in subprocess.check_output([adb,'devices'],text=True),'Порт эмулятора занят.')
    def run(*cmd,timeout=15):
        return subprocess.check_output([adb,'-s',sid,*cmd],timeout=timeout)
    with tempfile.TemporaryDirectory(prefix='cactos-avd-') as tmp:
        proc=subprocess.Popen([emu,'-avd',avd,'-port',port,'-datadir',tmp,'-data',tmp+'/data.img','-no-snapshot','-no-window','-no-audio','-no-boot-anim','-no-sdcard','-camera-back','none','-camera-front','none','-no-metrics'],stdout=subprocess.DEVNULL)
        try:
            print('Ожидание временного Android на ПК...',flush=True)
            for _ in range(150):
                need(proc.poll() is None,'Эмулятор завершился.')
                if sid+'\tdevice' in subprocess.check_output([adb,'devices'],text=True):
                    if run('shell','getprop','sys.boot_completed').strip()==b'1':break
                time.sleep(1)
            else:raise ValueError('Таймаут эмулятора')
            need(run('emu','avd','name').splitlines()[0].decode()==avd,'Другой AVD.')
            run('shell','wm','size','640x1056')
            run('shell','wm','density','300')
            need(b'Success' in run('install',str(path),timeout=120),'APK не установлен.')
            run('shell','monkey','-p',app.group(1),'-c','android.intent.category.LAUNCHER','1')
            size=[640,1056]
            def frame(g):
                need(proc.poll() is None,'AVD закрыт.')
                if g[0]=='back':run('shell','input','keyevent','4')
                elif g[0]!='idle':
                    x,y,a,b=g[1:] if g[0]=='tap' else (160,420,160,100) if g[0]=='down' else (160,100,160,420)
                    u,v,w,h=[str(n*size[i%2]//(320,528)[i%2]) for i,n in enumerate((x,y,a,b))]
                    if abs(x-a)+abs(y-b)<12:run('shell','input','tap',u,v)
                    else:run('shell','input','swipe',u,v,w,h,'230')
                buf,sz=picture(run('exec-out','screencap','-p'));size[:]=sz
                return buf
            yield frame
        finally:
            proc.terminate()
            try:proc.wait(12)
            except subprocess.TimeoutExpired:proc.kill();proc.wait()
def send(fd,b):
    b=memoryview(b)
    while b:
        if not select.select([], [fd],[],4)[1]:raise ValueError('USB write timeout')
        try:n=os.write(fd,b[:8192])
        except BlockingIOError:continue
        need(n>0,'USB closed');b=b[n:]
def loop(fd,mode,frame):
    send(fd,b'\r'+mode.encode()+b'06\r')
    buf=b''
    while True:
        need(select.select([fd],[],[],8)[0],'Нет ответа. Нужна 0.9.15 и закрытая console.')
        b=os.read(fd,256);need(b,'USB closed')
        buf=(buf+b)[-1024:]
        m=re.search(rb'C06 ([^\r\n]{1,60})[\r\n]',buf)
        if m is None:continue
        g=decode(m.group(1).decode('ascii','replace'));buf=b''
        data=frame(g);need(len(data)==506880,'Неверный размер кадра.')
        send(fd,b'F'+data)
        time.sleep(0.14)
def main(args):
    need(len(args)==(2 if args[0]=='web' else 3),'web https://example.org или apk ./app.apk MyAVD')
    devs=list(candidate());need(len(devs)==1,'Подключи ровно один CactOS.')
    fd=os.open(devs[0],os.O_RDWR|os.O_NOCTTY|os.O_NONBLOCK|os.O_NOFOLLOW)
    saved=termios.tcgetattr(fd)
    try:
        import PIL
        with (web(args[1]) if args[0]=='web' else apk(*args[1:])) as frame:
            tty.setraw(fd)
            print('Открой приложение USB. Выход Ctrl+C. В web можно ввести новый HTTPS-адрес или текст на ПК.')
            try:loop(fd,args[0],frame)
            finally:
                try:send(fd,b'Q')
                except (OSError,ValueError):pass
    except ImportError as e:raise ValueError('Проверь Pillow и Playwright в venv: '+str(e))
    finally:
        try:termios.tcsetattr(fd,termios.TCSANOW,saved)
        finally:os.close(fd)
