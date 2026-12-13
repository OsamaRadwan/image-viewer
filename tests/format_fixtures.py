"""Deterministic samples for the viewer's entire file-type registry."""
from pathlib import Path
import gzip
import io
import json
import re
import struct
import sys
import zlib
import zipfile

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root/'.build/packages'))
from PIL import Image, ImageDraw, features

out = root/'.build/fixtures/formats'
extra = root/'.build/fixtures/format-cases'
for folder in (out, extra):
    folder.mkdir(parents=True, exist_ok=True)
reference = root/'tests/reference'
pack = struct.pack
w,h = 96,64
photo = Image.new('RGB',(w,h),'red')
pen = ImageDraw.Draw(photo)
pen.rectangle((48,0,95,31), fill='lime')
pen.rectangle((0,32,47,63), fill='blue')
pen.rectangle((48,32,95,63), fill='white')
mono = Image.new('L',(w,h),0)
ImageDraw.Draw(mono).rectangle((48,0,95,63),fill=255)
frames = [Image.new('RGB',(w,h),c) for c in ('red','lime','blue')]
duration = [80,120,160]
assert features.check('avif') and features.check('webp') and features.check('jpg_2000')

def encode(image, fmt, **kwargs):
    stream=io.BytesIO()
    image.save(stream,fmt,**kwargs)
    return stream.getvalue()

def samples(exts, data):
    for ext in exts.split():
        (out/('sample.'+ext)).write_bytes(data)

def motion(fmt, **kwargs):
    return encode(frames[0],fmt,save_all=True,append_images=frames[1:],duration=duration,**kwargs)

samples('jpg jpeg jfif jpe jif jfi',encode(photo,'JPEG',quality=98,subsampling=0))
samples('png',encode(photo,'PNG'))
samples('apng',motion('PNG',loop=2))
samples('webp',encode(photo,'WEBP',lossless=True))
samples('gif',encode(photo,'GIF'))
samples('avif',encode(photo,'AVIF',quality=98,max_threads=2))
samples('avifs',motion('AVIF',quality=98,max_threads=2))
samples('heic heif hif',(reference/'sample.heic').read_bytes())
samples('jxl',(reference/'sample.jxl').read_bytes())
samples('tif',encode(photo,'TIFF',compression='tiff_lzw'))
samples('tiff',encode(photo,'TIFF',compression='tiff_adobe_deflate',save_all=True,append_images=frames))
samples('jp2',encode(photo,'JPEG2000'))
samples('j2k j2c jpc',encode(photo,'JPEG2000',no_jp2=True))
samples('bmp',encode(photo,'BMP'))
samples('dib',encode(photo,'BMP')[14:])
samples('pcx',encode(photo,'PCX'))
samples('dds',encode(photo,'DDS'))
samples('tga targa',encode(photo,'TGA',compression='tga_rle'))
samples('qoi',encode(photo,'QOI'))
samples('pbm',encode(mono.convert('1'),'PPM'))
samples('pgm',encode(mono,'PPM'))
samples('pnm ppm',encode(photo,'PPM'))
samples('pam',b'P7\nWIDTH 96\nHEIGHT 64\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n'+photo.convert('RGBA').tobytes())
samples('sgi rgb',encode(photo,'SGI'))
samples('rgba',encode(photo.convert('RGBA'),'SGI'))
samples('bw',encode(mono,'SGI'))
samples('xbm',encode(mono.convert('1'),'XBM'))
xpm=['/* XPM */','static char * tile[] = {','"96 64 4 1",','"r c #ff0000",','"g c #00ff00",','"b c #0000ff",','"w c #ffffff",']
xpm+=['"'+(48*'r'+48*'g' if y<32 else 48*'b'+48*'w')+'",' for y in range(64)]
samples('xpm',('\n'.join(xpm)+'\n};\n').encode())
samples('ras sun',pack('>8I',0x59a66a95,w,h,24,w*h*3,3,0,0)+photo.tobytes())
samples('ff farbfeld',b'farbfeld'+pack('>2I',w,h)+b''.join(bytes((v,v)) for v in photo.convert('RGBA').tobytes()))

svg=b'''<svg xmlns="http://www.w3.org/2000/svg" width="96" height="64" viewBox="0 0 96 64">
  <path fill="red" d="M0 0h48v32H0z"/><path fill="lime" d="M48 0h48v32H48z"/>
  <path fill="blue" d="M0 32h48v32H0z"/><path fill="white" d="M48 32h48v32H48z"/>
</svg>'''
samples('svg',svg)
samples('svgz',gzip.compress(svg,mtime=0))
for ext,mime,doc in [('kra','application/x-krita','maindoc.xml'),('ora','image/openraster','stack.xml')]:
    data=io.BytesIO()
    png=encode(photo,'PNG')
    with zipfile.ZipFile(data,'w') as archive:
        archive.writestr('mimetype',mime)
        archive.writestr(doc,'<image w="96" h="64"><stack><layer src="data/layer.png"/></stack></image>')
        archive.writestr('data/layer.png',png)
        archive.writestr('mergedimage.png',png,zipfile.ZIP_STORED if ext=='ora' else zipfile.ZIP_DEFLATED)
    samples(ext,data.getvalue())
(extra/'missing.ora').write_bytes(data.getvalue().replace(b'mergedimage.png',b'not-an-image.xx'))
(extra/'truncated.kra').write_bytes(data.getvalue()[:-42])

def lottie(width, height, fps):
    transform={k:dict(a=0,k=v) for k,v in
               [('p',[0,0,0]),('a',[0,0,0]),('s',[100,100,100]),('r',0),('o',100)]}
    layers=[dict(ddd=0,ind=i+1,ty=1,nm=color,sr=1,ks=transform,sw=width,sh=height,
                 sc=color,ip=i,op=i+1,st=0,bm=0) for i,color in enumerate(['#ff0000','#00ff00','#0000ff'])]
    data=dict(v='5.7.4',fr=fps,ip=0,op=3,w=width,h=height,ddd=0,assets=[],layers=layers)
    if width==512:
        data['tgs']=1
    return json.dumps(data,separators=(',',':')).encode('ascii')
def dot_lottie(version):
    data=io.BytesIO()
    with zipfile.ZipFile(data,'w',compression=zipfile.ZIP_DEFLATED) as archive:
        manifest={'version':str(version),'animations':[{'id':'colors'}]}
        if version==2:
            manifest['initial']={'animation':'colors'}
        archive.writestr('manifest.json',json.dumps(manifest))
        archive.writestr(('a/' if version==2 else 'animations/')+'colors.json',lottie(w,h,10))
    return data.getvalue()
samples('lot',lottie(w,h,10))
samples('lottie',dot_lottie(2))
samples('tgs',gzip.compress(lottie(512,512,60),mtime=0))
for suffix in ['lot','lottie','tgs']:
    (extra/('motion.'+suffix)).write_bytes((out/('sample.'+suffix)).read_bytes())
(extra/'vector.json').write_bytes(lottie(w,h,10))
(extra/'old.lottie').write_bytes(dot_lottie(1))
(extra/'bad.lottie').write_bytes(dot_lottie(2)[:-23])
(extra/'bad.lot').write_bytes(lottie(w,h,10)[:-14])
(extra/'bad.tgs').write_bytes(gzip.compress(b'{"layers":[]}'))
(extra/'large.lot').write_bytes(lottie(100000,40000,30))
(extra/'asset.lot').write_bytes(lottie(w,h,10).replace(b'"assets":[]',b'"assets":[{"p":"file:///x.png"}]'))
for ext,version in [('psd',1),('psb',2)]:
    header=b'8BPS'+pack('>H6xHIIHH',version,3,h,w,8,3)
    # Empty color and resource blocks, absent layers and an uncompressed composite.
    samples(ext,header+bytes(8+(4 if version==1 else 8)+2)+b''.join(channel.tobytes() for channel in photo.split()))

def xcf():
    # Two RGBA layers, with the upper layer offset to cover the lower half.
    # All level, layer and tile pointers are absolute file offsets.
    data=bytearray(b'gimp xcf file\0'+pack('>5IB',w,h,0,17,1,1)+bytes(8))
    def reserve(count):
        at=len(data)
        data.extend(bytes(count*4))
        return at
    def resolve(at):
        struct.pack_into('>I',data,at,len(data))
    refs=reserve(4)
    for i,(source,y) in enumerate([(photo.crop((0,32,w,h)),32),(photo.crop((0,0,w,32)).resize((w,h)),0)]):
        resolve(refs+4*i)
        width,height=source.size
        data.extend(pack('>4I',width,height,1,6)+b'layer\0')
        for tag,value in ((6,255),(7,0),(8,1)):
            data.extend(pack('>3I',tag,4,value))
        data.extend(pack('>4I',15,8,0,y)+bytes(8))
        hierarchy=reserve(2)
        resolve(hierarchy)
        data.extend(pack('>3I',width,height,4))
        level=reserve(2)
        resolve(level)
        data.extend(pack('>2I',width,height))
        tiles=reserve(3)
        for j,x in enumerate((0,64)):
            resolve(tiles+4*j)
            area=source.crop((x,0,min(width,x+64),height)).convert('RGBA')
            for channel in area.split():
                plane=channel.tobytes()
                data.extend(pack('>BH',128,len(plane))+plane)
    return data
samples('xcf',xcf())
(extra/'incomplete.xcf').write_bytes(xcf()[:24])

def icon(image,cursor=False):
    icons=[encode(image.resize((s,s),Image.Resampling.NEAREST),'PNG') for s in (16,64)]
    header=pack('<HHH',0,2 if cursor else 1,len(icons))
    offset=6+len(icons)*16
    for s,buf in zip((16,64),icons):
        header+=pack('<BBBBHHII',s,s,0,0,5 if cursor else 1,8 if cursor else 32,len(buf),offset)
        offset+=len(buf)
    return header+b''.join(icons)
samples('ico',icon(photo))
(extra/'classic.ico').write_bytes(encode(photo.resize((64,64)).convert('RGBA'),'ICO',sizes=[(32,32),(64,64)],bitmap_format='bmp'))
samples('cur',icon(photo,True))
def icns(tag,dim):
    payload=encode(photo.resize((dim,dim),Image.Resampling.NEAREST),'PNG')
    return tag+pack('>I',len(payload)+8)+payload
mac=icns(b'icp4',16)+icns(b'icp6',64)
samples('icns',b'icns'+pack('>I',len(mac)+8)+mac)
def riff(tag,data):
    return tag+pack('<I',len(data))+data+bytes(len(data)%2)
cursor_frames=b''.join(riff(b'icon',icon(i,True)) for i in frames)
ani=(b'ACON'+riff(b'anih',pack('<9I',36,3,3,64,64,32,1,6,3))+
     riff(b'rate',pack('<3I',6,9,12))+riff(b'seq ',pack('<3I',0,2,1))+
     riff(b'LIST',b'fram'+cursor_frames))
samples('ani',riff(b'RIFF',ani))

# 32-bit floating point PFM and Radiance RGBE at two exact endpoints.
def row(y):
    return [p for p in photo.crop((0,y,w,y+1)).get_flattened_data()]
pfm=b'PF\n96 64\n-1.0\n'
hdr=b'#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 64 +X 96\n'
for y in range(h):
    pfm+=b''.join(pack('<fff',*(c/255 for c in p)) for p in row(h-1-y))
    hdr+=b''.join(bytes([128 if c else 0 for c in p]+[129]) for p in row(y))
samples('pfm',pfm)
samples('hdr rgbe',hdr)

# A single-part OpenEXR with uncompressed scanlines and B, G, R float planes.
def attr(name,kind,value):
    return name+b'\0'+kind+b'\0'+pack('<i',len(value))+value
channels=b''.join(name+b'\0'+pack('<i4xii',2,1,1) for name in (b'B',b'G',b'R'))+b'\0'
box=pack('<iiii',0,0,w-1,h-1)
exr=(pack('<II',20000630,2)+attr(b'channels',b'chlist',channels)+attr(b'compression',b'compression',b'\0')+
     attr(b'dataWindow',b'box2i',box)+attr(b'displayWindow',b'box2i',box)+attr(b'lineOrder',b'lineOrder',b'\0')+
     attr(b'pixelAspectRatio',b'float',pack('<f',1))+attr(b'screenWindowCenter',b'v2f',bytes(8))+
     attr(b'screenWindowWidth',b'float',pack('<f',1))+b'\0')
offset=len(exr)+8*h
exr+=b''.join(pack('<Q',offset+y*(8+12*w)) for y in range(h))
for y in range(h):
    rgb=row(y)
    exr+=pack('<ii',y,12*w)+b''.join(pack('<f',p[c]/255) for c in (2,1,0) for p in rgb)
samples('exr',exr)

# A valid Bayer DNG (no embedded JPEG). One strip of 16-bit sensor values.
def dng():
    fields={}
    def tag(key,kind,values):
        if isinstance(values,bytes): data=values
        else:
            codes={1:'B',3:'H',4:'I',5:'I',10:'i'}
            data=pack('<'+codes[kind]*len(values),*values)
        fields[key]=(kind,len(data)//{1:1,2:1,3:2,4:4,5:8,10:8}[kind],data)
    tag(254,4,[0])
    for k,v in [(256,w),(257,h),(258,16),(259,1),(262,32803),(274,1),(277,1),(278,h),(284,1),(50778,21)]: tag(k,3,[v])
    tag(271,2,b'Image Viewer\0')
    tag(272,2,b'Synthetic CFA\0')
    tag(273,4,[0])
    tag(279,4,[2*w*h])
    tag(33421,3,[2,2])
    tag(33422,1,[0,1,1,2])
    tag(50706,1,[1,4,0,0])
    tag(50707,1,[1,1,0,0])
    tag(50708,2,b'Image Viewer Test Camera\0')
    tag(50714,3,[0])
    tag(50717,4,[65535])
    tag(50721,10,[v for x in (32405,-15371,-4985,-9693,18760,415,557,-2040,10570) for v in (x,10000)])
    tag(50728,5,[1,1,1,1,1,1])
    first=8+2+len(fields)*12+4
    def entries():
        table=extra=b''
        for key,(kind,n,data) in sorted(fields.items()):
            table+=pack('<HHI',key,kind,n)
            if len(data)<=4: table+=data.ljust(4,b'\0')
            else:
                table+=pack('<I',first+len(extra))
                extra+=data+bytes(len(data)%2)
        return b'II*\0'+pack('<IH',8,len(fields))+table+bytes(4)+extra
    tag(273,4,[len(entries())])
    raw=bytearray()
    for y in range(h):
        for x in range(w):
            c=photo.getpixel((x,y))[(y&1)+(x&1)]
            raw+=pack('<H',60000 if c else 0)
    return entries()+raw
samples('dng',dng())
samples('heics heifs',(reference/'motion.heics').read_bytes())
for ext,data in {
    'gif':motion('GIF',loop=0),
    'webp':motion('WEBP',loop=0,lossless=True),
    'png':motion('PNG',loop=0),
    'avif':motion('AVIF',quality=98,max_threads=2),
    'heic':(reference/'motion.heics').read_bytes(),
    'jxl':(reference/'motion.jxl').read_bytes(),
    'ani':(out/'sample.ani').read_bytes()
}.items():
    (extra/('motion.'+ext)).write_bytes(data)

# Frame 1 is a separate poster, excluded from playback. Subsequent patches
# exercise source/over, transparent replacement, previous and background.
def chunk(kind,part):
    return pack('>I',len(part))+kind+part+pack('>I',zlib.crc32(kind+part))

jng=b'\x8bJNG\r\n\x1a\n'+chunk(b'JHDR',pack('>IIBBBBBBBB',w,h,10,8,8,0,0,0,0,0))
jng+=chunk(b'JDAT',encode(photo,'JPEG',quality=98,subsampling=0))+chunk(b'IEND',b'')
samples('jng',jng)
mng=b'\x8aMNG\r\n\x1a\n'+chunk(b'MHDR',pack('>7I',w,h,1000,3,3,sum(duration),3))
mng+=chunk(b'TERM',pack('>BBII',3,0,0,0x7fffffff))
for frame,ms in zip(frames,duration):
    mng+=chunk(b'FRAM',b'\1\0\2\0\0\0'+pack('>I',ms))+encode(frame,'PNG')[8:]
mng+=chunk(b'MEND',b'')
samples('mng',mng)
(extra/'motion.mng').write_bytes(mng)
(extra/'incomplete.mng').write_bytes(mng[:-12])
samples('mpo',encode(photo,'MPO',save_all=True,append_images=[frames[-1]],quality=98,subsampling=0))
jpegs=[encode(frame,'JPEG',quality=98,subsampling=0) for frame in frames]
# A JPEG thumbnail inside an APP segment must not count as a separate frame.
thumb=encode(photo.resize((12,8)),'JPEG')
jpegs[0]=jpegs[0][:2]+b'\xff\xef'+pack('>H',2+len(thumb))+thumb+jpegs[0][2:]
samples('mjpeg mjpg',b''.join(jpegs))
(extra/'motion.mjpeg').write_bytes(b''.join(jpegs))
(extra/'broken.mjpeg').write_bytes(jpegs[0]+jpegs[1][:-10])

def rgba_data(width,height,color):
    return zlib.compress((b'\0'+bytes(color)*width)*height)
def control(index,width,height,x,y,disposal,blend):
    return chunk(b'fcTL',pack('>IIIIIHHBB',index,width,height,x,y,1,10,disposal,blend))
apng=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',pack('>IIBBBBB',8,4,8,6,0,0,0))
apng+=chunk(b'acTL',pack('>II',4,1))+chunk(b'IDAT',rgba_data(8,4,(0,255,0,255)))
for i,(x,y,width,height,rgba,dispose,blend) in enumerate([
        (0,0,8,4,(255,0,0,255),0,0),
        (0,0,4,4,(0,0,255,128),2,1),
        (4,0,4,4,(255,255,255,255),1,0),
        (0,0,2,4,(255,255,0,0),0,0)]):
    apng+=control(2*i,width,height,x,y,dispose,blend)
    apng+=chunk(b'fdAT',pack('>I',2*i+1)+rgba_data(width,height,rgba))
apng+=chunk(b'IEND',b'')
(extra/'patches.png').write_bytes(apng)
# The full 4K canvas exceeds the previous six-megapixel playback ceiling.
# The second frame is a small patch in the lower-right corner.
uhd=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',pack('>IIBBBBB',3840,2160,8,6,0,0,0))
uhd+=chunk(b'acTL',pack('>II',2,1))+control(0,3840,2160,0,0,0,0)
uhd+=chunk(b'IDAT',rgba_data(3840,2160,(255,0,0,255)))
uhd+=control(1,32,16,3808,2144,0,0)+chunk(b'fdAT',pack('>I',2)+rgba_data(32,16,(0,0,255,255)))
(extra/'ultra.png').write_bytes(uhd+chunk(b'IEND',b''))
uhd_frames=[Image.new('RGB',(3840,2160),c) for c in ('red','blue')]
(extra/'ultra.webp').write_bytes(encode(uhd_frames[0],'WEBP',save_all=True,append_images=uhd_frames[1:],
                                       duration=[100,100],loop=1,lossless=True,method=1))
del uhd_frames
(extra/'disguised.jpg').write_bytes((out/'sample.apng').read_bytes())
(extra/'extensionless').write_bytes((out/'sample.jxl').read_bytes())
(extra/'broken.apng').write_bytes(apng[:-18])
(extra/'badcrc.png').write_bytes(apng[:80]+bytes([apng[80]^1])+apng[81:])
(extra/'large.apng').write_bytes(apng[:8]+chunk(b'IHDR',pack('>IIBBBBB',6000,6000,8,6,0,0,0))+apng[33:])
(extra/'bad-index.ani').write_bytes((out/'sample.ani').read_bytes().replace(pack('<3I',0,2,1),pack('<3I',0,55,1)))
(extra/'missing.ani').write_bytes((out/'sample.ani').read_bytes()[:80])
(extra/'external.svg').write_bytes(svg.replace(b'</svg>',b'<image href="file:///C:/never-open.png"/></svg>'))
(extra/'url.svg').write_bytes(svg.replace(b'</svg>',b'<image href="https://example.invalid/test.png"/></svg>'))
(extra/'unsafe.svg').write_bytes(b'<!DOCTYPE svg [<!ENTITY label "test">]>'+svg)
(extra/'color.svg').write_bytes(svg.replace(b'fill="red"',b'fill="red" fill-opacity="0.5"'))
(extra/'tiny.svg').write_bytes(b'<svg xmlns="http://www.w3.org/2000/svg" width="16" height="8"><rect width="8" height="8" fill="red"/></svg>')
(extra/'broken.psd').write_bytes(b'8BPS'+bytes(12))
(extra/'broken.jxl').write_bytes(b'\xff\x0a\x0f')
(extra/'broken.heic').write_bytes((out/'sample.heic').read_bytes()[:35])
(extra/'bad.ico').write_bytes(b'\0\0\1\0\1\0'+b'\xff'*16)
(extra/'broken.exr').write_bytes(b'v/1\x01')
(extra/'nonimage.txt').write_text('not a picture')
(extra/'flipped.tiff').write_bytes(encode(photo,'TIFF',tiffinfo={274:6}))
(extra/'real-name.JPG').write_bytes((out/'sample.heic').read_bytes())
(extra/'animated.avifs').write_bytes((out/'sample.avifs').read_bytes())
(extra/'checker.pnm').write_bytes(b'P3\n# readable pixels\n2 1\n255\n255 0 0  0 0 255\n')

groups=re.findall(r'\{L"[^"]+", L"([a-z0-9 ]+)", L"[^"]+"\}',(root/'src/formats.hpp').read_text())
extensions=[ext for group in groups for ext in group.split()]
cameras={item['ext'] for item in json.loads((root/'tests/camera-samples.json').read_text('utf8'))}
assert cameras.issubset(extensions) and len(extensions)==len(set(extensions))
damaged=out.parent/'damaged-formats'
damaged.mkdir(exist_ok=True)
for ext in extensions:
    # A nonempty truncated file must fail cleanly, even if the extension is
    # registered and a different animation was active immediately beforehand.
    (damaged/('incomplete.'+ext)).write_bytes(b'\x01\xfd\x7f')
    if ext not in ('jxr','hdp','wdp') and ext not in cameras:
        assert (out/('sample.'+ext)).stat().st_size>0,ext
print(f'{len(extensions)-len(cameras)} generated formats including three WIC fixtures, {len(cameras)} camera files in the optional corpus.')
