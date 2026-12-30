"""Static DEX subset translator. Never loads Android/native code."""
import zipfile,struct,hashlib,zlib
from cactus_boot import need
def translate(path):
    try:
        with zipfile.ZipFile(path) as z:
            names=z.namelist()
            if len(names)>1024 or names.count('AndroidManifest.xml')!=1 or [n for n in names if n.endswith('.dex')]!=['classes.dex'] or any(n.endswith('.so') for n in names):raise ValueError
            info=z.getinfo('classes.dex')
            if not 112<=info.file_size<=4194304 or info.compress_type not in (0,8):raise ValueError
            data=z.read(info)
        return parse(data)
    except (ValueError,KeyError,IndexError,struct.error,zipfile.BadZipFile,RuntimeError,EOFError,zlib.error) as exc:
        raise ValueError('Этот APK повреждён или выходит за локальный набор DEX. Для доверенного APK доступен режим apk FILE.apk MyAVD.') from exc

def parse(d):
    def ok(test):
        if not test:raise ValueError
    def u(p):return struct.unpack_from('<I',d,p)[0]
    def h(p):return struct.unpack_from('<H',d,p)[0]
    ok(d[:4]==b'dex\n' and d[4:8] in (b'035\0',b'037\0',b'038\0',b'039\0') and u(32)==len(d) and u(36)==112 and u(8)==zlib.adler32(d[12:]))
    def leb(p):
        x=0
        for i in range(5):
            c=d[p];p+=1;x|=(c&127)<<(7*i)
            if c<128:return x,p
        raise ValueError
    def table(t,i,w):
        ok(i<u(t));p=u(t+4)+i*w;ok(112<=p<=len(d)-w);return p
    def string(i):
        _,p=leb(u(table(56,i,4)))
        return d[p:d.index(0,p,p+512)].decode()
    def typ(i):return string(u(table(64,i,4)))
    def method(i):
        p=table(88,i,8);q=table(72,h(p+2),12);r=u(q+8)
        n=u(r) if r else 0;ok(n<=5)
        return typ(h(p))+'->'+string(u(p+4))+'('+''.join(typ(h(r+4+2*k)) for k in range(n))+')'+typ(u(q+4))
    activity='Landroid/app/Activity;'
    ok(u(96)==1);cl=table(96,0,32);owner=typ(u(cl));ok(typ(u(cl+8))==activity)
    p=u(cl+24);counts=[]
    for _ in range(4):
        n,p=leb(p);counts.append(n)
    ok(counts[:2] in ([0,0],[0,1]) and counts[2:4] in ([1,1],[1,2]))
    if counts[1]:
        field,p=leb(p);_,p=leb(p);f=table(80,field,8)
        ok(typ(h(f))==owner and typ(h(f+2))=='I')
    methods={}
    for count in counts[2:]:
        idx=0
        for _ in range(count):
            diff,p=leb(p);idx+=diff;flags,p=leb(p);q,p=leb(p)
            ok(q and not flags&8 and not h(q+6) and 0<u(q+12)<=128)
            name=method(idx);ok(name.startswith(owner+'->'))
            methods[name[len(owner)+2:]]=(h(q),h(q+2),list(struct.unpack_from('<%dH'%u(q+12),d,q+16)))
    def start(name,argc):
        nonlocal w
        n,a,w=methods.pop(name);ok(a==argc and a<=n<=16);return n-a
    def take(op):
        v=w.pop(0);ok(v&255==op);return v>>8
    def call(op,name,*regs):
        k=take(op);idx=w.pop(0);r=w.pop(0)
        ok(k>>4==len(regs) and tuple((r>>(4*j))&15 for j in range(len(regs)))==regs and method(idx)==name)
    def end():ok(w==[14])
    w=[];this=start('<init>()V',1);call(0x70,activity+'-><init>()V',this);end()
    this=start('onCreate(Landroid/os/Bundle;)V',2)
    call(0x6f,activity+'->onCreate(Landroid/os/Bundle;)V',this,this+1)
    view=take(0x22);widget=typ(w.pop(0))
    ok(view<this and widget in ['Landroid/widget/Button;','Landroid/widget/TextView;'])
    call(0x70,widget+'-><init>(Landroid/content/Context;)V',view,this)
    reg=take(0x1a);ok(reg<this and reg!=view);text=string(w.pop(0))
    settext=widget+'->setText(Ljava/lang/CharSequence;)V'
    call(0x6e,settext,view,reg)
    click=bool(methods)
    if click:
        ok(widget=='Landroid/widget/Button;' and counts[1])
        call(0x6e,widget+'->setOnClickListener(Landroid/view/View$OnClickListener;)V',view,this)
    call(0x6e,activity+'->setContentView(Landroid/view/View;)V',this,view);end()
    title=owner[1:-1].split('/')[-1][:18]
    result=dict(id='apk_'+hashlib.sha256(d).hexdigest()[:12],title=title,mode='text',description=text,color=1)
    if click:
        this=start('onClick(Landroid/view/View;)V',2);button=this+1
        ok(take(0x1f)==button and typ(w.pop(0))==widget)
        pair=take(0x52);r=pair&15
        ok(pair>>4==this and r<this and w.pop(0)==field and take(0xd8)==r)
        v=w.pop(0);ok(v&255==r);step=(v>>8)-256*(v>>15)
        ok(take(0x59)==pair and w.pop(0)==field)
        call(0x71,'Ljava/lang/Integer;->toString(I)Ljava/lang/String;',r)
        ok(take(0x0c)==r);call(0x6e,settext,button,r);end()
        result.update(mode='apk',description='APK / '+title,columns=1,buttons=[[text,'add',step]])
    ok(not methods);return result
