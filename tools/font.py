from PIL import Image,ImageFont,ImageDraw
from pathlib import Path
src=Path(__file__).resolve().parents[1]/'src'
chars=''.join(chr(i) for i in range(32,127))+''.join(chr(i) for i in range(1040,1104))+'Ёё'
with open(src/'face.h','w') as f:
 for n,name,sz in [(0,'Sans',24),(1,'Sans-Bold',32),(2,'Sans-Bold',48),(3,'SansMono',25),(4,'Sans-Bold',116)]:
    font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVu'+name+'.ttf',sz)
    data=b''; metrics=[]
    for c in (chars if n!=4 else chars[:27]):
        a,b,d,e=font.getbbox(c,anchor='ls')
        im=Image.new('L',(d-a,e-b))
        ImageDraw.Draw(im).text((-a,-b),c,font=font,fill=255,anchor='ls')
        metrics.append((len(data),a,b,d-a,e-b,round(font.getlength(c))))
        data+=im.tobytes()
    print('static const unsigned char pixels%d[]={'%n,file=f)
    for i in range(0,len(data),80):print(','.join(map(str,data[i:i+80]))+',',file=f)
    print('};\nstatic const int dims%d[][6]={'%n,file=f)
    for m in metrics:print('{'+','.join(map(str,m))+'},',file=f)
    print('};',file=f)
