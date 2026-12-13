"""Regenerate the tiny synthetic HEIF / JPEG XL reference files on Windows.
Only needed when changing the samples. See tests/README.md for encoder versions.
"""
from pathlib import Path
import ctypes as c
import os
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
build = root / '.build'
out = root / 'tests' / 'reference'
out.mkdir(exist_ok=True)
sys.path[:0] = [str(build/'packages'), str(build/'heif-bundle')]
from PIL import Image, ImageDraw

heif_path = next((build/'heif-bundle').rglob('libheif-*.dll'))
dll_dir = os.add_dll_directory(str(heif_path.parent))
from pillow_heif import register_heif_opener
register_heif_opener()

w, h = 96, 64
image = Image.new('RGB', (w,h), 'red')
pen = ImageDraw.Draw(image)
pen.rectangle((48,0,95,31), fill='lime')
pen.rectangle((0,32,47,63), fill='blue')
pen.rectangle((48,32,95,63), fill='white')
image.save(out/'sample.heic', quality=98)
image.save(build/'reference.png')
frames = [Image.new('RGB', (w,h), color) for color in ('red','lime','blue')]
frames[0].save(build/'reference.gif', save_all=True, append_images=frames[1:],
               duration=[80,120,160], loop=0)
for name, source in [('sample','reference.png'), ('motion','reference.gif')]:
    subprocess.run([build/'jxl-bundle/x64-windows/bin/cjxl.exe',build/source,out/(name+'.jxl'),
                    '-d','0','-e','2','--num_threads=2'], check=True)

# libheif writes a timed HEVC sequence, unlike a collection of still HEICs.
lib=c.CDLL(str(heif_path))
ptr=c.c_void_p
class Error(c.Structure):
    _fields_=[('code',c.c_int), ('detail',c.c_int), ('message',c.c_char_p)]
def call(name, result, *args):
    f=getattr(lib,'heif_'+name)
    f.restype=result
    value=f(*args)
    if result is Error and value.code:
        raise RuntimeError(name,value.code,value.message)
    return value
ctx=ptr(call('context_alloc',ptr))
enc,track=ptr(),ptr()
call('context_get_encoder_for_format',Error,ctx,1,c.byref(enc))
call('encoder_set_lossy_quality',Error,enc,96)
track_options=ptr(call('track_options_alloc',ptr))
call('track_options_set_timescale',None,track_options,1000)
options=ptr(call('sequence_encoding_options_alloc',ptr))
call('context_add_visual_sequence_track',Error,ctx,w,h,int.from_bytes(b'pict','big'),
     track_options,options,c.byref(track))
for frame, delay in zip(frames, [80,120,160]):
    img=ptr()
    call('image_create',Error,w,h,1,10,c.byref(img))
    call('image_add_plane',Error,img,10,w,h,8)
    stride=c.c_int()
    raw=call('image_get_plane',ptr,img,10,c.byref(stride))
    assert raw and stride.value>=w*3
    rgb=frame.tobytes()
    for y in range(h):
        c.memmove(raw+y*stride.value,rgb[y*w*3:(y+1)*w*3],w*3)
    call('image_set_duration',None,img,delay)
    call('track_encode_sequence_image',Error,track,img,enc,options)
    call('image_release',None,img)
call('track_encode_end_of_sequence',Error,track,enc)
call('context_write_to_file',Error,ctx,os.fsencode(out/'motion.heics'))
call('sequence_encoding_options_release',None,options)
call('track_options_release',None,track_options)
call('track_release',None,track)
call('encoder_release',None,enc)
call('context_free',None,ctx)
