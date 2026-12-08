import sys, os, ctypes, array, struct
sf = ctypes.CDLL('libsndfile.so.1')
class INFO(ctypes.Structure):
    _fields_=[('frames',ctypes.c_int64),('samplerate',ctypes.c_int),('channels',ctypes.c_int),('format',ctypes.c_int),('sections',ctypes.c_int),('seekable',ctypes.c_int)]
sf.sf_open.restype=ctypes.c_void_p; sf.sf_open.argtypes=[ctypes.c_char_p,ctypes.c_int,ctypes.POINTER(INFO)]
sf.sf_readf_float.restype=ctypes.c_int64; sf.sf_readf_float.argtypes=[ctypes.c_void_p,ctypes.POINTER(ctypes.c_float),ctypes.c_int64]
sf.sf_close.argtypes=[ctypes.c_void_p]
def conv(src,dst):
    i=INFO(); h=sf.sf_open(src.encode(),0x10,ctypes.byref(i))
    if not h: print('fail',src); return
    n=i.frames; c=i.channels
    if n<=0 or n>48000*900 or c<1 or c>8: print('bad',src); return
    b=(ctypes.c_float*(n*c))(); g=sf.sf_readf_float(h,b,n); sf.sf_close(h)
    a=array.array('f',bytes(b)[:g*c*4])
    d=bytes(a)
    with open(dst,'wb') as f:
        f.write(b'RIFF'+struct.pack('<I',36+len(d))+b'WAVEfmt '+struct.pack('<IHHIIHH',16,3,c,i.samplerate,i.samplerate*c*4,c*4,32)+b'data'+struct.pack('<I',len(d))+d)
root,out=sys.argv[1],sys.argv[2]
os.makedirs(out)
for dp,_,fs in os.walk(root):
    for fn in fs:
        if fn.lower().endswith(('.ogg','.mp3','.wav','.flac')):
            rel=os.path.relpath(os.path.join(dp,fn),root)
            dst=os.path.join(out,rel.replace('/','__'))
            dst=os.path.splitext(dst)[0]+'.wav'
            conv(os.path.join(dp,fn),dst)
