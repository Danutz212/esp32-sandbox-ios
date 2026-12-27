# Builds the logo files from brand/logo-64.png (the Danutz DIY logo, 64 x 64 pixels)
import os
from PIL import Image, ImageDraw, ImageFont
H=os.path.dirname(os.path.abspath(__file__)); A=H+'/../assets/'
im=Image.open(H+'/logo-64.png').convert('RGBA'); bg=im.getpixel((0,0)); m=im.copy(); st=[(0,0)]; seen={(0,0)}
while st:
    x,y=st.pop(); m.putpixel((x,y),(0,0,0,0))
    for q in ((x+1,y),(x-1,y),(x,y+1),(x,y-1)):
        if 0<=q[0]<64 and 0<=q[1]<64 and q not in seen and im.getpixel(q)==bg: seen.add(q); st.append(q)
for box in ((0,0,11,12),(52,0,64,12),(0,50,11,64),(52,50,64,64)): m.paste((0,0,0,0),box)   # the header has its own stars
b=m.getbbox(); n=max(b[2]-b[0],b[3]-b[1]); q=Image.new('RGBA',(n,n)); q.paste(m.crop(b),((n-b[2]+b[0])//2,(n-b[3]+b[1])//2)); q.resize((n*5,n*5),0).save(A+'mark.png')
k=Image.new('L',(2048,2048),0); ImageDraw.Draw(k).rounded_rectangle((0,0,2047,2047),360,fill=255)
t=im.resize((512,512),0); t.putalpha(k.resize((512,512),Image.LANCZOS)); t.save(H+'/tile-512.png')
t.resize((256,256),Image.LANCZOS).save(A+'logo.png'); t.save(H+'/app.ico',sizes=[(s,s) for s in (16,24,32,48,64,128,256)])
s=Image.new('RGBA',(860,160),(38,40,44,0)); s.alpha_composite(t.resize((160,160),Image.LANCZOS),(0,0)); d=ImageDraw.Draw(s)
f=lambda n,z: ImageFont.truetype(A+n,z)
d.text((190,72),'Esp32 Sandbox',font=f('Inter-SemiBold.otf',62),fill=(10,14,39,255),anchor='ls'); d.text((190,138),'danutz-diy.com',font=f('Inter-Medium.otf',48),fill=(92,70,214,255),anchor='ls')
s.crop((0,0,s.getbbox()[2],160)).save(A+'stamp.png')
