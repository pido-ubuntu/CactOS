"""FOG1 compiler and CDC installer. All fixed-width values are little endian."""
import os,select,struct,termios,tty,time,sys,json,re,zlib,shutil
from pathlib import Path
from cactus_boot import need
OPS='add set mul div digit plus minus times split equals clear toggle reset lap'.split()
def field(x,n):
    need(isinstance(x,str) and re.fullmatch('[ -~А-Яа-яЁё]+',x) and len(x.encode())<n,'Проверь строку (до %d байт) %r'%(n-1,x))
    return x.encode()
def pack(d):
    need(isinstance(d,dict) and set(d)<=set('id title description mode columns color initial buttons'.split()),'Неверные поля JSON')
    i=d['id'];need(isinstance(i,str) and re.fullmatch('[a-z][a-z0-9_]{0,22}',i),'Неверный id')
    mode=['number','timer','text','apk'].index(d.get('mode','number'))
    rows=d.get('buttons',[]);cols=d.get('columns',2);color=d.get('color',0)
    need(isinstance(rows,list) and type(cols)==int and 1<=cols<=4 and len(rows)<=4*cols and type(color)==int and 0<=color<=2,'До 4x4 кнопок, цвет 0..2')
    def number(x):
        need(type(x)==int and abs(x)<=999999999,'Число вне диапазона')
        return x
    b=struct.pack('<24s48s104s4Bi',i.encode(),field(d['title'],48),field(d['description'],104),mode,cols,color,len(rows),number(d.get('initial',0)))
    for row in rows:
        need(isinstance(row,list) and len(row) in (2,3),'Кнопка [название, операция, аргумент]')
        op=OPS.index(row[1]);arg=number(row[2] if len(row)==3 else 0)
        need((op>=11)==(mode==1) and mode!=2 and (op!=4 or 0<=arg<=9) and (op>4 or len(row)==3),'Неверная операция')
        b+=struct.pack('<24sIi',field(row[0],24),op,arg)
    b=b.ljust(696,b'\0')
    return struct.pack('<4sI',b'FOG1',zlib.crc32(b))+b
def check(b):
    need(len(b)==704 and b[:4]==b'FOG1' and zlib.crc32(b[8:])==int.from_bytes(b[4:8],'little'),'Неверный FOG1 или CRC')
    return b
def text(d):
    """Текстовый .fog для блокнота (парсится на устройстве из /system/apps)."""
    pack(d)
    lines=['# КактОС .fog (текст для блокнота)','id: '+d['id'],'title: '+d['title'],'description: '+d['description']]
    if 'mode' in d:lines.append('mode: '+d['mode'])
    if 'columns' in d:lines.append('columns: '+str(d['columns']))
    if 'color' in d:lines.append('color: '+str(d['color']))
    if 'initial' in d:lines.append('initial: '+str(d['initial']))
    for row in d.get('buttons',[]):
        arg=str(row[2]) if len(row)==3 else '0'
        lines.append('button: %s | %s | %s'%(row[0],row[1],arg))
    return ('\n'.join(lines)+'\n').encode('utf-8')
def parse_text(b):
    need(b[:4]!=b'FOG1','Это бинарный FOG1')
    try:s=b.decode('utf-8')
    except UnicodeDecodeError:raise ValueError('Текстовый .fog должен быть UTF-8')
    d={};buttons=[]
    for line in s.splitlines():
        line=line.strip()
        if not line or line.startswith('#'):continue
        need(':' in line,'Строка без «ключ: значение»: '+line[:40])
        k,v=line.split(':',1);k=k.strip();v=v.strip()
        if k=='id':d['id']=v
        elif k=='title':d['title']=v
        elif k in ('description','desc'):d['description']=v
        elif k=='mode':d['mode']=v
        elif k in ('columns','cols'):d['columns']=int(v)
        elif k=='color':d['color']=int(v)
        elif k=='initial':d['initial']=int(v)
        elif k in ('button','key'):
            parts=[x.strip() for x in v.split('|')]
            need(len(parts) in (2,3),'Кнопка: название | операция | аргумент')
            row=[parts[0],parts[1]]
            if len(parts)>2:row.append(int(parts[2]))
            buttons.append(row)
        else:raise ValueError('Неизвестный ключ: '+k)
    if buttons:d['buttons']=buttons
    return pack(d)
def load(b):
    if len(b)==704 and b[:4]==b'FOG1':return check(b)
    return parse_text(b)
def install(b):
    from link import candidate,send
    devs=list(candidate());need(len(devs)==1,'Подключи КактОС 0.9.18 и закрой консоль.')
    fd=os.open(devs[0],os.O_RDWR|os.O_NOCTTY|os.O_NONBLOCK|os.O_NOFOLLOW)
    def wait(word):
        buf=b'';end=time.monotonic()+6
        while len(buf)<4096 and select.select([fd],[],[],max(0,end-time.monotonic()))[0]:
            r=os.read(fd,256)
            if not r:break
            buf+=r
            if word in buf:return
            if b'FOG ERROR' in buf:raise ValueError('Телефон отклонил пакет. Проверь формат и лимит 12 приложений.')
        raise ValueError('Нет ответа КактОС 0.9.18')
    try:
        saved=termios.tcgetattr(fd)
        try:
            tty.setraw(fd);send(fd,b'\rfog08\r');wait(b'FOG READY');send(fd,b);wait(b'FOG OK')
        finally:termios.tcsetattr(fd,termios.TCSANOW,saved)
    finally:os.close(fd)
    print('Готово. Открой Приложения. Установка в RAM до перезагрузки.')
def main(a):
    if a[0]=='txt':
        need(len(a) in (2,3),'txt FILE.json [OUT.fog]')
        p=Path(a[1]);need(p.stat().st_size<=16777216,'Файл больше 16 МиБ')
        b=text(json.loads(p.read_text()))
        out=Path(a[2]) if len(a)==3 else p.with_suffix('.fog')
        with out.open('xb') as f:f.write(b)
        print(out,'— текст, копируй в /system/apps или в блокнот');return
    if a[0]=='container':
        need(len(a) in (2,3),'container FILE.apk [DIR]')
        p=Path(a[1]);need(p.stat().st_size<=16777216 and p.suffix.lower()=='.apk','Ожидается .apk')
        from dex import translate
        d=translate(p)
        out=Path(a[2]) if len(a)==3 else Path(d['id'])
        out.mkdir(parents=True,exist_ok=True)
        with (out/'app.fog').open('wb') as f:f.write(text(d))
        shutil.copyfile(p,out/'app.apk')
        print(out,'— APK-контейнер: app.fog + app.apk (каталог в /system/apk)');return
    need(len(a) in (2,3) and (a[0] in ('pack','apk-import') or len(a)==2),'pack FILE.json [OUT.fog] | apk-import FILE.apk [OUT.fog] | install FILE.fog')
    p=Path(a[1]);need(p.stat().st_size<=16777216,'Файл больше 16 МиБ')
    if a[0]=='pack':b=pack(json.loads(p.read_text()))
    elif a[0] in ('apk','apk-import') or p.suffix.lower()=='.apk':
        from dex import translate
        b=pack(translate(p))
    else:b=load(p.read_bytes())
    if a[0] in ('install','apk'):return install(b)
    out=Path(a[2]) if len(a)==3 else p.with_suffix('.fog')
    need(out.suffix=='.fog','Укажи .fog')
    with out.open('xb') as f:f.write(b)
    print(out)

