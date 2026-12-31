"""Generate synthetic, deterministic codec and performance fixtures. No personal files are read."""
from pathlib import Path
import sys
root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / '.build' / 'packages'))
from PIL import Image, ImageCms, ImageDraw, features

out = root / '.build' / 'fixtures'
out.mkdir(parents=True, exist_ok=True)
assert features.check("webp")
sample = Image.new("RGB",(160,100))
pen = ImageDraw.Draw(sample)
for box, color in [((0,0,79,49),'#ff0000'), ((80,0,159,49),'#00ff00'),
                   ((0,50,79,99),'#0000ff'), ((80,50,159,99),'#ffffff')]:
    pen.rectangle(box,fill=color)
exif=Image.Exif()
for i in range(1,9):
    exif[274]=i
    sample.save(out / f'orientation{i}.jpg',quality=98,subsampling=0,exif=exif)
exif[274]=6
sample.save(out/'portrait.png',exif=exif)
sample.save(out/'portrait.webp',exif=exif,lossless=True)
sample.save(out/'four.bmp')
if features.check("avif"):
    sample.save(out/'sample.avif',quality=92)
sample.convert('CMYK').save(out/'cmyk.jpg',quality=96)
sample.save(out/'progressive.jpg',quality=95,progressive=True)
srgb=ImageCms.ImageCmsProfile(ImageCms.createProfile('sRGB')).tobytes()
sample.save(out/'profile.png',icc_profile=srgb)
# Point all three tone curves at a linear function in a copy of the sRGB profile.
import struct
linear=bytearray(srgb)
for j in range(struct.unpack_from('>I',srgb,128)[0]):
    k=132+12*j
    if srgb[k:k+4] in [b'rTRC',b'gTRC',b'bTRC']:
        struct.pack_into('>II',linear,k+4,len(srgb),16)
linear.extend(struct.pack('>4sIII',b'para',0,0,0x10000))
struct.pack_into('>I',linear,0,len(linear))
linear[84:100]=bytes(16)
gray=bytearray(linear[:128])
gray[16:20]=b'GRAY'
gray+=struct.pack('>I4sII4sII',2,b'wtpt',156,20,b'kTRC',176,16)
gray+=struct.pack('>4sIIII',b'XYZ ',0,63190,65536,54061)
gray+=linear[-16:]
struct.pack_into('>I',gray,0,len(gray))
Image.new('L',(16,16),128).save(out/'gray.png',icc_profile=bytes(gray))
cmyk_profile=(root/'.build'/'Little-CMS-lcms2.20'/'testbed'/'test1.icc').read_bytes()
ink=Image.new('CMYK',(16,16),(10,200,80,16))
ink.save(out/'print.jpg',icc_profile=cmyk_profile,quality=100)
import io
profile=ImageCms.ImageCmsProfile(io.BytesIO(cmyk_profile))
reference=ImageCms.profileToProfile(ink,profile,ImageCms.createProfile('sRGB'),outputMode='RGB')
reference.save(out/'print-reference.bmp')
for fmt in ['png','webp','jpg']:
    Image.new('RGB',(16,16),(128,128,128)).save(out/f'linear.{fmt}',lossless=True,icc_profile=bytes(linear))
sample.save(out/'bad-profile.png',icc_profile=b'Not an ICC profile')
sample.save(out/'صورة ٢.png')
rgba=Image.new('RGBA',(120,80),(255,80,0,0))
ImageDraw.Draw(rgba).rectangle((30,10,90,70),fill=(255,80,0,128))
for fmt in ['png','webp']:
    rgba.save(out / f'alpha.{fmt}',lossless=True)
frames = [Image.new("RGB",(120,80),c) for c in ['red','green','blue']]
for fmt in ['gif','webp']:
    frames[0].save(out/f'motion.{fmt}',save_all=True,append_images=frames[1:],
                   duration=[80,120,160],loop=2,lossless=True)
    frames[0].save(out/f'loop.{fmt}',save_all=True,append_images=frames[1:],
                   duration=[120,120,120],loop=0,lossless=True)
frames[0].save(out/'once.gif',save_all=True,append_images=frames[1:],duration=100)
sample.save(out/'single.gif')
(out/'damaged.jpg').write_bytes(b'\xff\xd8Not an image')
(out/'empty.png').write_bytes(b'')
(out/'offline.heic').write_bytes(b'\x00\x00\x00\x18ftypheic')
(out/'offline.avif').write_bytes(b'\x00\x00\x00\x18ftypavif')
seq=out/'browse'
seq.mkdir(exist_ok=True)
for name in ['Photo1','Photo2','Photo10']:
    sample.save(seq / (name+'.png'))
(seq/'Photo3.jpg').write_bytes(b'invalid')
(seq/'unrelated.txt').write_bytes(b'')
(seq/'vector.dat').write_bytes(b'')
(seq/'sub').mkdir(exist_ok=True)
sample.save(seq/'sub'/'Photo4.png')
# Exercise mislabeled downloads using only the generated pictures.
mixed=out/'mixed'
mixed.mkdir(exist_ok=True)
for source, name in [
    ('progressive.jpg','Photo1.jpg'), ('alpha.png','Photo2.jpg'),
    ('orientation6.jpg','Photo3.png'), ('motion.webp','Photo4.jpg'),
    ('motion.gif','Photo5.webp'), ('four.bmp','Photo6.gif'),
    ('portrait.png','Photo7.JPG')
]:
    (mixed/name).write_bytes((out/source).read_bytes())
if features.check("avif"):
    (mixed/'Photo8.jpg').write_bytes((out/'sample.avif').read_bytes())
(mixed/'truncated.jpg').write_bytes((out/'alpha.png').read_bytes()[:12])
def standard(size, n, file):
    w,h=size
    # Deterministic gradients with high frequency features in every corner.
    image=Image.new('RGB',size)
    d=ImageDraw.Draw(image)
    for j in range(h):
        d.line((0,j,w-1,j),fill=(j*110//h+25,(n*13+j*180//h)%256,210-j*70//h))
    for row in range(0,h,70):
        for col in range(0,w,64):
            c=(row*3+col*5+n*47)%256
            d.ellipse((col,row,col+43,row+43),fill=(c, 255-c, (c+120)%256))
    for x,y in [(0,0),(w-128,0),(0,h-128),(w-128,h-128)]:
        for i in range(128):
            d.line((x+i,y,x+i,y+127),fill="white" if i%2==0 else "black")
    exif[274]=6 if n%4==3 else 1
    image.save(file,quality=92,exif=exif)
perf=out/'standard'
perf.mkdir(exist_ok=True)
for i in range(1,7):
    standard((4000,3000),i,perf/f'Photo{i}.jpg')
standard((8000,6000),0,out/'large.jpg')
# The directory itself must exceed MAX_PATH so the test exercises the search
# wildcard as well as each file. This works with Windows long paths disabled.
deep=Path('\\\\?\\'+str(out)) / ('a'*128) / ('b'*128) / 'صور طويلة'
deep.mkdir(parents=True,exist_ok=True)
for source,target in [(perf/'Photo1.jpg','Frame1.jpg'),(perf/'Photo2.jpg','Frame2.jpg'),
                      (out/'صورة ٢.png','Frame10.png'),(out/'motion.gif','Frame20.gif')]:
    (deep/target).write_bytes(source.read_bytes())
print("Test files ready",out)

