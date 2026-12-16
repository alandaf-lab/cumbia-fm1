#!/usr/bin/env python3
"""El DJ del boom bap en el color REBELDE: rastas, audífonos con su cable y lentes oscuros. 4 cuadros (uno por tiempo)
a partir de un solo dibujo, assets/dj_rastas/dj.png: la cabeza cabecea en el 1 y el 3 y los surcos del disco giran.
Escribe assets/gfx/dj_rastas_0..3.png (84 x 90, del tamaño del DJ de gorra).

    python3 tools/gen_dj_rastas.py
"""
import numpy as np, cv2
from PIL import Image, ImageFilter
ROOT=__import__('pathlib').Path(__file__).resolve().parent.parent
S=np.array(Image.open(ROOT/'assets/dj_rastas/dj.png').convert('L')).astype(np.float32); S=np.where(S>110,255.0,0.0)
# el cable de los audífonos: del auricular, por la espalda, a la tornamesa
import numpy as _np
pts=_np.array([(832,262),(870,330),(930,430),(975,560),(1000,690),(1040,800),(1060,870)],float)
t=_np.linspace(0,1,200)
def cr(P,t):  # curva suave por los puntos (Catmull-Rom)
    out=[]
    for i in range(len(P)-1):
        p0=P[max(i-1,0)];p1=P[i];p2=P[i+1];p3=P[min(i+2,len(P)-1)]
        for u in _np.linspace(0,1,40,endpoint=False):
            out.append(0.5*((2*p1)+(-p0+p2)*u+(2*p0-5*p1+4*p2-p3)*u*u+(-p0+3*p1-3*p2+p3)*u**3))
    out.append(P[-1]); return _np.array(out)
_c=cr(pts,t).astype(_np.int32)
_m=_np.zeros(S.shape,_np.uint8); cv2.polylines(_m,[_c.reshape(-1,1,2)],False,255,14,cv2.LINE_AA)
S=_np.maximum(S,_m.astype(_np.float32)); S=_np.where(S>110,255.0,0.0)
H,W=S.shape; YY,XX=np.mgrid[0:H,0:W].astype(np.float32)
# cabeza: gira hacia adelante, se desvanece hacia el cuello
WH=np.clip((480-YY)/90.0,0,1)*np.clip((XX-440)/30,0,1)*np.clip((880-XX)/30,0,1)
def headwarp(img,ang):
    a=np.deg2rad(ang)*WH; cx,cy=680.,470.; dx,dy=XX-cx,YY-cy
    return cv2.remap(img,(cx+dx*np.cos(a)-dy*np.sin(a)).astype(np.float32),(cy+dx*np.sin(a)+dy*np.cos(a)).astype(np.float32),cv2.INTER_CUBIC)
# el disco: los surcos giran (en el espacio del círculo)
CX,CY,RX,RY=528.,953.,250.,100.
e=((XX-CX)/RX)**2+((YY-CY)/RY)**2
lab=((XX-543)/118.)**2+((YY-933)/48.)**2
ring=(e<0.9)&(lab>1.15)&~((XX>460)&(XX<660)&(YY>740)&(YY<975))&~((XX<470)&(YY>955))
def spin(img,th):
    t=np.deg2rad(th); u=(XX-CX)/RX; v=(YY-CY)/RY
    su=u*np.cos(t)-v*np.sin(t); sv=u*np.sin(t)+v*np.cos(t)
    src=np.where(ring,img,0).astype(np.float32)
    r=cv2.remap(src,(CX+su*RX).astype(np.float32),(CY+sv*RY).astype(np.float32),cv2.INTER_CUBIC)
    return np.where(ring,r,img)
def frame(k,grow=5):
    f=spin(S,-35*k)
    f=headwarp(f,(-4 if k%2==0 else 0))
    im=Image.fromarray(np.clip(f,0,255).astype(np.uint8)).crop((85,50,1145,1180)).filter(ImageFilter.MaxFilter(grow))
    return im
for k in range(4):
    frame(k).resize((84,90),Image.LANCZOS).save(ROOT/'assets/gfx'/f'dj_rastas_{k}.png')
print('dj de rastas: 4 cuadros')
