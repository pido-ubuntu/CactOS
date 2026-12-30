"""Reproducible, uncompressed newc initramfs. No root privileges required."""
import stat
from pathlib import Path
out=Path(__file__).resolve().parents[1]/'out'
def pack(binary):
    b=bytearray()
    def entry(number,name,mode,data=b'',major=0,minor=0):
        name=name.encode('ascii')+b'\0'
        fields=(number,mode,0,0,2 if stat.S_ISDIR(mode) else 1,0,len(data),0,0,major,minor,len(name),0)
        b.extend(b'070701'+b''.join(b'%08x'%v for v in fields)+name)
        b.extend(bytes(-len(b)%4)); b.extend(data); b.extend(bytes(-len(b)%4))
    for i,name in enumerate(('dev','proc','sys','tmp','run'),1):
        entry(i,name,stat.S_IFDIR|(0o1777 if name=='tmp' else 0o755))
    entry(6,'dev/console',stat.S_IFCHR|0o600,major=5,minor=1)
    entry(7,'dev/null',stat.S_IFCHR|0o666,major=1,minor=3)
    entry(8,'system',stat.S_IFDIR|0o755)
    entry(9,'init',stat.S_IFREG|0o755,(out/'stage1').read_bytes())
    entry(10,'rescue',stat.S_IFREG|0o755,binary)
    entry(100,'TRAILER!!!',0)
    b.extend(bytes(-len(b)%512))
    return b
for arch in ('arm64',):
    binary=(out/f'cactus-{arch}').read_bytes()
    assert binary[:4]==b'\x7fELF' and int.from_bytes(binary[18:20],'little')=={'arm':40,'arm64':183,'x86':3}[arch]
    (out/f'initramfs-{arch}.cpio').write_bytes(pack(binary))
