"""Offline diagnostic repacker, legacy Android v0/v1/v2 only. No flasher."""
from pathlib import Path
import gzip, hashlib, os, stat, struct, sys, zipfile, zlib
MAX=128*1024*1024
LIMIT=64*1024*1024
HEADER=(1632,1648,1660)
MTK=b'\x88\x16\x88\x58'
def need(ok,why):
    if not ok: raise ValueError(why)
def u32(b,i): return struct.unpack_from('<I',b,i)[0]
def align(n,a):return (n+a-1)//a*a
def sha(data):return hashlib.sha256(data).hexdigest()
def arch(k):
    if k.startswith(MTK): k=k[512:]
    if k.startswith(b'\x1f\x8b'):
        try:k=zlib.decompressobj(31).decompress(k,256)
        except zlib.error:return None
    if k[56:60]==b'ARM\x64':return 'arm64'
    if k[36:40]==b'\x18\x28\x6f\x01':return 'arm'
    return None

class Legacy:
    def __init__(self,data):
        need(2048<=len(data)<=MAX and data[:8]==b'ANDROID!','Не найден стандартный Android boot.')
        self.v=u32(data,40)
        need(self.v<3,'Поддерживаются только стандартные boot v0–v2.')
        p=self.page=u32(data,36)
        need(p in (2048,4096,8192,16384,32768,65536) and len(data)>=p,'Неверный размер страницы.')
        self.head=data[:p]
        if self.v: need(u32(data,1644)==HEADER[self.v],'Нестандартный размер заголовка v1/v2.')
        sizes=[u32(data,8),u32(data,16),u32(data,24)]
        if self.v:sizes.append(u32(data,1632))
        if self.v==2:sizes.append(u32(data,1648))
        need(sizes[0]>=64,'Секция ядра пуста или повреждена.')
        self.parts=[]
        off=p
        for index,size in enumerate(sizes):
            if index==3 and size:
                need(struct.unpack_from('<Q',data,1636)[0]==off,'Нестандартный offset recovery_dtbo.')
            need(off+size<=len(data),'Секция выходит за конец образа.')
            self.parts.append(data[off:off+size])
            off+=align(size,p)
        self.end=off
        self.extra=data[off:]
        self.footer=data[-64:-60]==b'AVBf'
        self.has_tail=bool(self.extra.strip(b'\0\xff'))
        self.kind=arch(self.parts[0])
        self.cmd=(data[64:576].split(b'\0',1)[0]+data[608:1632].split(b'\0',1)[0]).split()
    def part_id(self):
        # The legacy format specifies an internal SHA-1 checksum, not a signature.
        h=hashlib.sha1(usedforsecurity=False)
        for part in self.parts:
            h.update(part); h.update(struct.pack('<I',len(part)))
        return h.digest()
    def summary(self):
        print(f'Android boot v{self.v}, page={self.page}, arch={self.kind or "unknown"}')
        print(' '.join(f'{name}={len(raw)}' for name,raw in zip(('kernel','ramdisk','second','recovery_dtbo','dtb'),self.parts)))
        print('ramdisk_magic='+self.parts[1][:4].hex(),
              'skip_initramfs='+str(b'skip_initramfs' in self.cmd),
              'avb_footer='+str(self.footer),'extra_payload='+str(self.has_tail))
        print('kernel_sha256='+sha(self.parts[0]))
    def rebuild(self,cpio):
        need(self.kind,'Архитектура ядра не распознана. Не буду угадывать.')
        need(self.parts[1] and u32(self.head,20),'У этого образа нет обычного ramdisk с адресом загрузки.')
        need(not self.parts[1].startswith(MTK) and not self.parts[0].startswith(MTK),
             'Обнаружена дополнительная MTK-обёртка. Требуется отдельный разбор.')
        need(not self.parts[2] and not any(self.parts[3:4]),'Есть second или recovery_dtbo. Требуется отдельный разбор.')
        need(not any(c in (b'skip_initramfs',b'noinitrd') or
                     (c.startswith(b'rdinit=') and c!=b'rdinit=/init') for c in self.cmd),
             'Параметры запуска препятствуют штатному запуску /init. Сборка остановлена.')
        need(not self.has_tail or self.footer,'Обнаружены дополнительные данные после секций. Требуется проверка.')
        need(cpio.startswith(b'070701') and b'init\0' in cpio,'Ожидался newc с /init.')
        orig=self.parts[1]
        if orig.startswith(b'\x1f\x8b'):ram=gzip.compress(cpio,compresslevel=9,mtime=0)
        else: ram=cpio
        check_memory(self,ram,cpio)
        self.parts[1]=ram
        h=bytearray(self.head)
        struct.pack_into('<I',h,16,len(ram))
        h[576:608]=self.part_id()+bytes(12)
        # kernel and any appended DTB stay byte-identical. No AVB data is signed or reused.
        for part in self.parts:
            h+=part
            h+=bytes(-len(h)%self.page)
        need(len(h)<=LIMIT,'Получилось больше 64 МиБ.')
        return bytes(h)

def read_image(path):
    p=Path(path)
    st=p.stat()
    need(stat.S_ISREG(st.st_mode) and st.st_size<=MAX,'Нужен обычный файл boot.img до 128 МиБ.')
    return p.read_bytes()
def resource(path):
    if zipfile.is_zipfile(sys.argv[0]):
        with zipfile.ZipFile(sys.argv[0]) as z: return z.read(path)
    return (Path(__file__).parent/path).read_bytes()
def verify_pair(source,target):
    a=Legacy(source);b=Legacy(target)
    need(a.kind and a.kind==b.kind and a.page==b.page and a.v==b.v,'Разный тип образов.')
    need(a.parts[0]==b.parts[0] and a.parts[2:]==b.parts[2:],'Ядро или DTB отличаются.')
    def rest(x):return x[:16]+x[20:576]+x[608:]
    need(rest(a.head)==rest(b.head),'Изменены посторонние поля заголовка.')
    need(b.head[576:608]==b.part_id()+bytes(12),'Не сходится ID секций.')
    need(not b.extra and len(target)==b.end,'Длина образа не сходится.')
    expected=resource('out/initramfs-'+a.kind+'.cpio')
    ram=b.parts[1]
    if ram.startswith(b'\x1f\x8b'):
        z=zlib.decompressobj(31)
        ram=z.decompress(ram,len(expected)+1)
        need(z.eof and not z.unused_data,'Некорректный gzip.')
    need(ram==expected,'Другой initramfs.')
    print('OK: kernel / DTB / header / ramdisk / boot ID')

def check_memory(a,ram,cpio):
    # This is the memory layout from the owner's ArrowOS boot header.
    # No kernel, DTB or boot block is copied from that reference.
    k,r,t=(u32(a.head,i) for i in (12,20,32))
    d=struct.unpack_from('<Q',a.head,1652)[0] if a.v==2 else 0
    before=len(a.parts[1])
    print(f'ramdisk {before} -> {len(ram)} B, cpio {len(cpio)} B, page {a.page}')
    print(f'kernel={k:#x} ramdisk={r:#x} tags={t:#x} dtb={d:#x}')
    if len(ram)<=before:return
    need(r==0x51b00000 and k==0x40080000,
         'Адреса ядра или ramdisk отличаются от образца ArrowOS. Сохрани строки с адресами.')
    # Compare page-rounded spans to the reference, not the current short payload.
    size=align(len(ram),a.page)
    need(size<=align(837080,2048) and len(cpio)<=1840896,
         'Ramdisk выходит за диапазон образца ArrowOS.')
    hdr=zlib.decompressobj(31).decompress(a.parts[0],64)
    need(len(hdr)==64 and hdr[56:60]==b'ARM\x64','Нет заголовка ARM64.')
    declared=struct.unpack_from('<Q',hdr,16)[0]
    z=zlib.decompressobj(31)
    unpacked=z.decompress(a.parts[0],96*1024**2)
    need(z.eof and declared>0,'Нельзя проверить размер ARM64 Image.')
    ksize=align(max(declared,len(unpacked),len(a.parts[0])),a.page)
    need(k+ksize<=r and r+size<=2**32,'Пересечение ядра с ramdisk или переполнение адреса.')
    dtlen=len(a.parts[4]) if a.v==2 else 0
    need(not dtlen or d,'Нет адреса DTB.')
    for name,addr,n in [('tags',t,max(len(z.unused_data),dtlen,a.page)),('DTB',d,dtlen)]:
        if not addr or not n:continue
        end=addr+align(n,a.page)
        need(end<=2**32 and (end<=r or addr>=r+size) and (end<=k or addr>=k+ksize),
             'Пересечение с '+name+' или переполнение адреса.')
    print(f'OK ramdisk [{r:#x}, {r+size:#x}) внутри диапазона образца ArrowOS.')
