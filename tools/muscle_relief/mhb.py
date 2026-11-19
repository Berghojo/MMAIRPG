"""Reads assets/human/makehuman.mhb (written by tools/import_makehuman.py): base vertices, meshes with UVs,
morph target sizes, joint centres, weight groups and per-vertex weights (load.groups, load.weights)."""
import struct, numpy as np
def load(path):
    d=open(path,'rb').read(); p=[0]
    def g(fmt):
        v=struct.unpack_from('<'+fmt,d,p[0]); p[0]+=struct.calcsize('<'+fmt); return v
    def s():
        n=g('B')[0]; v=d[p[0]:p[0]+n].decode(); p[0]+=n; return v
    assert d[:4]==b'MMHB'; p[0]=4; assert g('I')[0]==1
    nb=g('I')[0]; base=np.frombuffer(d,dtype='<f4',count=nb*3,offset=p[0]).reshape(-1,3).copy(); p[0]+=nb*12
    meshes={}
    for _ in range(g('I')[0]):
        name=s(); n=g('I')[0]
        arr=np.frombuffer(d,dtype=np.dtype([('v','<u4'),('u','<f4'),('w','<f4')]),count=n,offset=p[0]); p[0]+=n*12
        nt=g('I')[0]; idx=np.frombuffer(d,dtype='<u4',count=nt*3,offset=p[0]).reshape(-1,3).copy(); p[0]+=nt*12
        meshes[name]=(arr['v'].copy(), np.stack([arr['u'],arr['w']],1), idx)
    targets={}
    for _ in range(g('I')[0]):
        name=s(); n=g('I')[0]; p[0]+=n*8; targets[name]=n
    joints={}
    for _ in range(g('I')[0]):
        name=s(); c=g('B')[0]; vs=g('%dH'%c); joints[name]=base[list(vs)].mean(0)
    groups=[s() for _ in range(g('I')[0])]
    w=np.frombuffer(d,dtype=np.uint8,count=nb*8,offset=p[0]).reshape(-1,8)
    load.groups=groups; load.weights=w
    return base, meshes, targets, joints
