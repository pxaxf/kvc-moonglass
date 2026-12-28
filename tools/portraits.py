from PIL import Image; import numpy as np
for i,o in enumerate([0,2,3,4,5,6]):
    a=np.asarray(Image.open(f'/tmp/s/port{i}_0.ppm')).astype(float); b=np.asarray(Image.open(f'/tmp/s/port{i}_1.ppm')).astype(float)
    if i==0: print(a.shape,a[2,2],b[2,2])
    B0,B1=a[2,2],b[2,2]; al=np.clip(1-((b-a)/np.maximum(B1-B0,1)).max(2) if 1 else 0,0,1)
    c=np.where(al[...,None]>.01,(a-B0*(1-al[...,None]))/np.maximum(al[...,None],.01),0)
    im=Image.fromarray(np.uint8(np.dstack([np.clip(c,0,255),al*255])),'RGBA'); old=Image.open(f'assets/portraits/p{o}.png'); h,w=al.shape; s=min(h,w)
    im=im.crop(((w-s)//2,(h-s)//2,(w+s)//2,(h+s)//2)); print(old.size,im.size,old.getbbox(),im.getbbox()); im.resize(old.size,Image.LANCZOS).save(f'/tmp/s/np{o}.png')
