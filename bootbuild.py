"""CactOS 0.9.18 / build and TWRP updater for cactus."""
import argparse,subprocess,sys,struct,zlib,gzip,zipfile
from pathlib import Path
from cactus_boot import Legacy,need,sha,read_image,resource,verify_pair,check_memory
ORIGINALS={
    '5763807a477c414731337d5fc4afb8e9531eb21fe7b88a7649448062e6066a25',
    '42c4f4c0d91c94ceeab4a2da27669897ca79f3ea40c0eea743887f6e345fc453',
}
SYSTEM_SHA='768d11e4ef3fc16f6de532e3eae87f3a408e12dbe2aa7a0cb638916e0596f302'
CPIO='out/initramfs-arm64.cpio'
SYS='out/cactos-0.9.18-system.img'
OLD=b'skip_initramfs\0'
NEW=b'cact_initramfs\0'
def unpack(k):
    z=zlib.decompressobj(31)
    raw=z.decompress(k,96*1024*1024)
    need(z.eof and raw[56:60]==b'ARM\x64','Ожидался gzip ARM64 Image.')
    tail=z.unused_data
    rest=tail
    while rest and rest.strip(b'\0'):
        rest=rest.lstrip(b'\0')
        need(rest[:4]==b'\xd0\x0d\xfe\xed' and len(rest)>=40,'Неизвестный хвост ядра.')
        n=int.from_bytes(rest[4:8],'big')
        need(40<=n<=len(rest),'Некорректный DTB.')
        rest=rest[n:]
    return raw,tail

def prepare(data,verbose=True):
    a=Legacy(data)
    need(a.kind=='arm64' and a.v in (0,1,2),'Нужен ARM64 boot v0–v2.')
    raw,tail=unpack(a.parts[0])
    if verbose:print('boot v%d, ARM64, kernel %d, appended %d, DTB %d'%(a.v,len(raw),len(tail),len(a.parts[-1]) if a.v==2 else 0))
    need(raw.count(OLD)==1 and NEW not in raw and raw[raw.index(OLD)-1:raw.index(OLD)]==b'\0',
         'Нет единственного отдельного параметра skip_initramfs. Нужен разбор этого ядра.')
    pos=raw.index(OLD)
    # Only rename this Linux setup option. No code bytes or address changes.
    patched=raw[:pos]+NEW+raw[pos+len(OLD):]
    need(len(patched)==len(raw) and patched.replace(NEW,OLD)==raw,'Проверка изменения ядра.')
    if verbose:print('skip_initramfs -> cact_initramfs, offset',hex(pos))
    cmd=a.head[64:576].split(b'\0',1)[0]
    need(not a.head[608:1632].strip(b'\0') and not any(x.startswith((b'androidboot.cactos=',b'cact_initramfs')) for x in a.cmd),'Нестандартная cmdline.')
    cmd=cmd.rstrip()+b' androidboot.cactos=v0918'
    if b'rdinit=/init' not in a.cmd:cmd+=b' rdinit=/init'
    need(len(cmd)<512,'Слишком длинная cmdline.')
    a.head=a.head[:64]+cmd.ljust(512,b'\0')+a.head[576:]
    return a,patched,tail

def build(data):
    a,raw,tail=prepare(data)
    k=gzip.compress(raw,compresslevel=9,mtime=0)+tail
    a.parts[0]=k
    a.head=a.head[:8]+struct.pack('<I',len(k))+a.head[12:]
    image=a.rebuild(resource('out/initramfs-arm64.cpio'))
    need(len(image)<=len(data),'Размер больше раздела.')
    return image

def check(data,image):
    a,raw,tail=prepare(data,False)
    b=Legacy(image)
    need(unpack(b.parts[0])==(raw,tail),'Ядро или добавленные DTB изменены.')
    need(len(image)<=len(data),'Размер больше раздела.')
    # Construct an in-memory reference with checked kernel and expected command line.
    k=b.parts[0]
    a.parts[0]=k
    a.head=a.head[:8]+struct.pack('<I',len(k))+a.head[12:]
    ref=a.head+b''.join(p+bytes(-len(p)%a.page) for p in a.parts)
    verify_pair(ref,image)
    check_memory(a,b.parts[1],resource(CPIO))
    print('CactOS 0.9.18, байт',len(image),'SHA256',sha(image))

if __name__=="__main__":
    data=read_image(sys.argv[1])
    need(sha(data) in ORIGINALS,'Unexpected source boot')
    im=build(data)
    check(data,im)
    Path('out/boot.img').write_bytes(im)
