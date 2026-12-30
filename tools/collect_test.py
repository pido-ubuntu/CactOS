import os,sys,zipfile,tempfile,hashlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import collect
os.environ["TEST_ARM"]=str(Path(__file__).resolve().parents[1]/"out"/"cactus-arm64")
def fake(*cmd):
    q=' '.join(cmd)
    if 'version' in q:return b'3.5'
    if 'id -u' in q:return b'0'
    if 'getprop' in q:return b'cactus'
    if '/proc/mounts' in q:return b'/dev/block/test /vendor ext4 ro 0 0'
    if 'find' in q:return b'/vendor/lib/modules/wlan.ko\n/vendor/lib64/egl/libGLES_POWERVR.so\n/vendor/firmware/WIFI_RAM_CODE.bin\n/vendor/firmware/nvram\n/data/secret\n/vendor/bin/sh\n/vendor/lib/modules/../evil.ko\n/vendor/lib64/libhidlmemory.so'
    data=b'\x7fELF\x02\0vermagic=4.9.190+\0'
    if "libhidlmemory.so" in q:data=Path(os.environ["TEST_ARM"]).read_bytes()
    if cmd[0]=="pull":Path(cmd[2]).write_bytes(data);return b""
    if 'stat' in q:return str(len(data)).encode()
    if 'sha256sum' in q:return hashlib.sha256(data).hexdigest().encode()
    if 'cat' in q:return data
    raise AssertionError(q)
collect.adb=fake
with tempfile.TemporaryDirectory() as t:
    os.chdir(t);collect.inventory()
    with zipfile.ZipFile('cactus-drivers.zip') as z:
        assert len(z.namelist())==5 and b'ELF64 vermagic=4.9.190+' in z.read('inventory.txt')
    collect.inventory(True)
    with zipfile.ZipFile("gpu-tree.zip") as z:assert set(z.namelist())=={"inventory.txt","dependencies.txt","vendor/lib64/libhidlmemory.so"}
print('PASS inventory')
