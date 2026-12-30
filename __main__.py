"""Offline image extraction. Device writes are left to fastboot."""
import shutil,os,sys,zipfile,subprocess,tempfile,re
from pathlib import Path
from cactus_boot import need,sha,resource
OLD='beaed6018e8b5a2706002d604002538972b4e4f596cab8dd31a858c7edca01fe'
def prepare():
    os.environ['PATH']+=':/usr/sbin:/sbin'
    boot=resource('out/boot.img');system=resource('out/cactos-0.9.17-system.img')
    need(sha(boot)=='ac829274de52591b857fe0c7cf140604628db1e37af870f849358c3d380607a0' and sha(system)=='a943cad9424c1174c2acf3c6bbc3b81f5dcc701617e1c276b438788dc06e91a9','Повреждены образы')
    dest=Path.cwd()/'cactos-fb0917'
    need(not dest.exists(),'Папка cactos-fb0917 уже есть. Сохрани её перед новой сборкой.')
    with tempfile.TemporaryDirectory(dir='.') as tmp:
        td=Path(tmp).resolve()
        (td/'boot.img').write_bytes(boot)
        img=td/'system.img';img.write_bytes(system)
        def dbg(cmd,file='system.img',write=False):
            return subprocess.run(['debugfs']+(['-w'] if write else [])+['-R',cmd,file],cwd=td,capture_output=True,check=True).stdout
        prev=Path(sys.argv[0]).resolve().with_name('CactOS-0.9.3-ready.zip')
        if not prev.exists():prev=Path.cwd()/prev.name
        if prev.exists() and '--base' not in sys.argv:
            with zipfile.ZipFile(prev) as z:
                name='out/cactos-0.9.3-system.img'
                need(z.getinfo(name).file_size==len(system),'Размер старой сборки')
                old=z.read(name)
            need(sha(old)==OLD,'Другая сборка ready. Для чистого образа запусти с --base.')
            (td/'old.img').write_bytes(old)
            listing=dbg('ls -p /gpu64','old.img').decode()
            names=[v.split('/')[5] for v in listing.splitlines() if v.startswith('/') and len(v.split('/'))>6 and v.split('/')[5] not in ('.','..')]
            need(names,'Нет каталога gpu64, для чистого образа запусти с --base.')
            dbg('mkdir /gpu64',write=True)
            for n in names:
                need(re.fullmatch(r'[a-zA-Z0-9._+@-]+',n),'Имя библиотеки')
                raw=dbg('cat /gpu64/'+n,'old.img')
                need(raw.startswith(b'\x7fELF\x02'),'Ожидалась ELF64 '+n)
                (td/'lib.tmp').write_bytes(raw);(td/'lib.tmp').chmod(0o644)
                dbg('write lib.tmp /gpu64/'+n,write=True)
                need(dbg('cat /gpu64/'+n)==raw,'Проверка '+n)
            dbg('set_inode_field /gpu64 mode 040755',write=True)
            print('Перенесено библиотек GPU',len(names))
            exports={
                'libutils.so':['_ZN7android23sp_report_stack_pointerEv'],
                'libbase.so':['_ZN7android4base10LogMessageC1EPKcjNS0_11LogSeverityES3_i','_ZN7android4base9ShouldLogENS0_11LogSeverityEPKc'],
                'libhidlmemory.so':['_ZN7android8hardware9mapMemoryERKNS0_11hidl_memoryE']}
            problems=[]
            for want,syms in exports.items():
                if want not in names:
                    problems.append(want)
                    continue
                (td/'lib.tmp').write_bytes(dbg('cat /gpu64/'+want))
                if shutil.which('readelf'):
                    lines=subprocess.check_output(['readelf','-W','--dyn-syms',str(td/'lib.tmp')],text=True).splitlines()
                    have={row.split()[7].split('@')[0] for row in lines if len(row.split())>=8 and row.split()[6]!='UND' and row.split()[4] in ('GLOBAL','WEAK')}
                    problems.extend(want+' '+sym for sym in syms if sym not in have)
            if problems:print('GPU: неполный комплект, ожидается CPU. Не хватает',*problems)
            elif shutil.which('readelf'):print('GPU: 3 библиотеки и 4 нужных символа найдены. EGL проверяется при запуске.')
            else:print('GPU: 3 библиотеки найдены. Для проверки символов нужен readelf.')
            (td/'old.img').unlink();(td/'lib.tmp').unlink()
        else:print('Базовый system без дополнительных библиотек GPU из ready.')
        subprocess.run(['e2fsck','-fn',str(img)],check=True)
        for n in ['bin/cactos','bin/androidtest','bin/wpa_supplicant','bin/dhcpcd','bin/dns-hook','bin/renderer','lib64/libprops_cact.so','lib64/libcactandroid.so']:
            need(dbg('cat /'+n)==resource('out/cactus-arm64' if n=='bin/cactos' else 'runtime/'+n),'Повреждён '+n)
        for n in ('apps/calc.fog','apps/watch.fog','apps/counter.fog','apk/apk_ec996c3271ee/app.fog','apk/apk_ec996c3271ee/app.apk'):
            need(dbg('cat /'+n)==resource('system/'+n),'Повреждено приложение '+n)
        need((td/'boot.img').read_bytes()==boot and img.stat().st_size==len(system),'Проверка образов')
        td.rename(dest)
    print('Готово',dest,'• на телефон ничего не записано.')
def main():
    a=sys.argv[1:]
    if a in ([],['--base']):return prepare()
    if a==['logs']:
        import diagnostics
        return diagnostics.main()
    if a==['console']:
        import cactus_serial
        return cactus_serial.run()
    if a[0] in ('web','apk'):
        import link
        return link.main(a)
    if a[0] in ('pack','install','apk-import','txt','container'):
        import fog
        return fog.main(a)
    raise ValueError('console | --base | web URL | apk FILE AVD | pack JSON | install FOG | apk-import APK')
if __name__=='__main__':
    try:main()
    except (ValueError,KeyError,OSError,zipfile.BadZipFile,subprocess.SubprocessError) as e:sys.exit('СТОП: '+str(e))
