"""Build the viewer's multi-size Windows icon from geometric shapes (Python 3)."""
from math import hypot
from struct import pack
from pathlib import Path
from zlib import crc32, compress

def gradient(a,b,t):
    t=min(1,max(0,t))
    return tuple(x*(1-t)+y*t for x,y in zip(a,b))

def landscape(x,y):
    d=hypot(max(0,abs(x-.5)-.262),max(0,abs(y-.5)-.207))
    if d > .209:
        return None
    color=gradient((65,74,208),(151,213,255),y*1.52)
    if hypot(x-.72,y-.333)<.106:
        color=(255,239,179)
    if y>.37+abs(.33-x)*.95:
        color=gradient((156,255,238),(33,138,216),y*2-.8)
    if y>.37 and x>.33 and y>.37+(x-.33)*.95:
        color=gradient((86,209,242),(26,88,216),y*2-.8)
    if y>.52+abs(.765-x)*.64:
        color=gradient((46,131,246),(33,56,168),y*2-.9)
    if y>.66+x*.32-.12*x*x:
        color=gradient((44,88,204),(29,36,133),y*2-1.2)
    if d>.197:
        color=gradient(color,(221,244,255),.42)
    return color

def png(n):
    def chunk(tag,data):
        return pack(">I",len(data))+tag+data+pack(">I",crc32(tag+data))
    raw=bytearray()
    count=4 if n<128 else 2
    for j in range(n):
        raw.append(0)
        for i in range(n):
            pixels=[landscape((i+(a+.5)/count)/n,(j+(b+.5)/count)/n)
                    for b in range(count) for a in range(count)]
            rgb=[p for p in pixels if p]
            raw.extend([round(sum(c)/len(c)) for c in zip(*rgb)] if rgb else [0,0,0])
            raw.append(round(255*len(rgb)/len(pixels)))
    return (bytes.fromhex('89504e470d0a1a0a')+
            chunk(b'IHDR',pack('>IIBBBBB',n,n,8,6,0,0,0))+
            chunk(b'IDAT',compress(raw,9))+chunk(b'IEND',b''))

sizes=[16,20,24,32,40,48,64,96,128,256]
header=pack("<HHH",0,1,len(sizes))
body=b''
for size in sizes:
    image=png(size)
    header+=pack("<BBBBHHII",size%256,size%256,0,0,1,32,len(image),6+16*len(sizes)+len(body))
    body+=image
Path(__file__).with_name("viewer.ico").write_bytes(header+body)

