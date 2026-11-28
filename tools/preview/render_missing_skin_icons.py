"""Render missing bundled previews from their own GLB geometry and materials.

Offline asset tool; requires numpy and Pillow, not required by the client/build.
"""
import io
import json
import re
import struct
from pathlib import Path
import numpy as np
from PIL import Image

ROOT=Path(__file__).resolve().parents[2]


def render(path):
    raw=path.read_bytes();length=struct.unpack_from('<I',raw,12)[0]
    doc=json.loads(raw[20:20+length]);binary=raw[28+length:]
    def accessor(index):
        a=doc['accessors'][index];v=doc['bufferViews'][a['bufferView']]
        dtype={5126:'<f4',5125:'<u4',5123:'<u2',5121:'u1'}[a['componentType']]
        size={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']]
        offset=v.get('byteOffset',0)+a.get('byteOffset',0)
        return np.ndarray((a['count'],size),dtype=dtype,buffer=binary,offset=offset,
                          strides=(v.get('byteStride',np.dtype(dtype).itemsize*size),np.dtype(dtype).itemsize)).copy()
    def matrix(node):
        if 'matrix' in node:return np.array(node['matrix']).reshape(4,4).T
        x,y,z,w=node.get('rotation',[0,0,0,1]);m=np.eye(4)
        m[:3,:3]=np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],
                            [2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],
                            [2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])@np.diag(node.get('scale',[1,1,1]))
        m[:3,3]=node.get('translation',[0,0,0]);return m
    meshes=[];muzzles=[]
    def visit(index,parent):
        node=doc['nodes'][index]
        arm=bool(re.search(r'(^|_)(arm|hand)(_|$)',node.get('name','').lower()))
        transform=parent@matrix(node)
        if 'mesh' in node and not arm:
            for p in doc['meshes'][node['mesh']]['primitives']:
                if p.get('mode',4)!=4:continue
                pos=accessor(p['attributes']['POSITION']);pos=(np.c_[pos,np.ones(len(pos))]@transform.T)[:,:3]
                uv=accessor(p['attributes']['TEXCOORD_0']) if 'TEXCOORD_0' in p['attributes'] else np.zeros((len(pos),2))
                indices=accessor(p['indices']).reshape(-1,3) if 'indices' in p else np.arange(len(pos)).reshape(-1,3)
                material=doc.get('materials',[{}])[p.get('material',0)]
                meshes.append((pos,uv,indices,material))
                if 'barrel' in node.get('name','').lower():muzzles.append(pos.mean(0))
        for child in node.get('children',[]):visit(child,transform)
    roots=doc['scenes'][doc.get('scene',0)]['nodes']
    for node in roots:visit(node,np.eye(4))
    points=np.concatenate([p for p,_,_,_ in meshes]);center=(points.min(0)+points.max(0))*.5
    _,vectors=np.linalg.eigh(np.cov((points-center).T));right=vectors[:,-1]
    if right[np.argmax(np.abs(right))]<0:right=-right
    if muzzles and np.dot(np.mean(muzzles,axis=0)-center,right)<0:right=-right
    up=np.array([0.,1.,0.]);up-=right*np.dot(up,right)
    if np.linalg.norm(up)<.1:up=np.array([1.,0.,0.])-right*right[0]
    up/=np.linalg.norm(up);depth=np.cross(right,up);depth=depth+.28*up+.18*right;depth/=np.linalg.norm(depth)
    right=np.cross(up,depth);right/=np.linalg.norm(right);up=np.cross(depth,right)
    angle=np.deg2rad(35);r=right*np.cos(angle)-up*np.sin(angle);u=right*np.sin(angle)+up*np.cos(angle)
    basis=np.array([r,u,depth]);projected=(points-center)@basis.T
    low=projected[:,:2].min(0);high=projected[:,:2].max(0);size=1024
    scale=(size-100)/max(high-low);offset=(low+high)*.5
    pixels=np.zeros((size,size,4),dtype=np.uint8);zbuffer=np.full((size,size),-np.inf)
    textures={}
    def texture(index):
        if index not in textures:
            image=doc['images'][doc['textures'][index]['source']];v=doc['bufferViews'][image['bufferView']]
            data=binary[v.get('byteOffset',0):v.get('byteOffset',0)+v['byteLength']]
            textures[index]=np.asarray(Image.open(io.BytesIO(data)).convert('RGBA'))
        return textures[index]
    for pos,uv,triangles,material in meshes:
        projected=(pos-center)@basis.T;screen=(projected[:,:2]-offset)*scale+size*.5;screen[:,1]=size-screen[:,1]
        pbr=material.get('pbrMetallicRoughness',{});factor=np.array(pbr.get('baseColorFactor',[1,1,1,1]))
        tex=texture(pbr['baseColorTexture']['index']) if 'baseColorTexture' in pbr else None
        for indices in triangles:
            p=screen[indices];z=projected[indices,2]
            left,top=np.maximum(np.floor(p.min(0)).astype(int),0);right_edge,bottom=np.minimum(np.ceil(p.max(0)).astype(int),size-1)
            if right_edge<left or bottom<top:continue
            a,b,c=p;den=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1])
            if abs(den)<1e-8:continue
            yy,xx=np.mgrid[top:bottom+1,left:right_edge+1];xx=xx+.5;yy=yy+.5
            w0=((b[1]-c[1])*(xx-c[0])+(c[0]-b[0])*(yy-c[1]))/den
            w1=((c[1]-a[1])*(xx-c[0])+(a[0]-c[0])*(yy-c[1]))/den;w2=1-w0-w1
            zz=w0*z[0]+w1*z[1]+w2*z[2];old=zbuffer[top:bottom+1,left:right_edge+1]
            mask=(w0>=-1e-6)&(w1>=-1e-6)&(w2>=-1e-6)&(zz>=old-1e-7)
            if not mask.any():continue
            if tex is not None:
                uv_tri=uv[indices];coords=w0[...,None]*uv_tri[0]+w1[...,None]*uv_tri[1]+w2[...,None]*uv_tri[2]
                tx=np.minimum((np.mod(coords[...,0],1)*tex.shape[1]).astype(int),tex.shape[1]-1)
                ty=np.minimum((np.mod(coords[...,1],1)*tex.shape[0]).astype(int),tex.shape[0]-1)
                rgba=tex[ty,tx].astype(float)*factor
            else:rgba=np.broadcast_to(factor*255,(*mask.shape,4)).copy()
            mask&=rgba[...,3]>127
            normal=np.cross(pos[indices[1]]-pos[indices[0]],pos[indices[2]]-pos[indices[0]])
            normal/=max(np.linalg.norm(normal),1e-9);light=.72+.28*abs(np.dot(normal,depth*.8+up*.4))
            rgba[...,:3]*=light;rgba=np.clip(rgba,0,255).astype(np.uint8)
            pixels[top:bottom+1,left:right_edge+1][mask]=rgba[mask];old[mask]=zz[mask]
    return Image.fromarray(pixels).resize((512,512),Image.Resampling.LANCZOS)


def main():
    header=ROOT/'src/client/modules/visuals/skin_bundle_catalog.hpp';text=header.read_text()
    resources=ROOT/'src/client/modules/visuals/skin_bundle.rc';rc=resources.read_text()
    records=list(re.finditer(r'\{"([a-z0-9_]+)","([a-z0-9_]+)",(\d+),0\}',text))
    next_resource=max([39999]+[int(value) for value in re.findall(r'^(\d+)\s+RCDATA',rc,re.M)])+1
    checkpoint=ROOT/'build/skin-preview-checkpoint.json'
    completed=set(json.loads(checkpoint.read_text())) if checkpoint.exists() else set()
    for index,record in enumerate(records):
        weapon,variant,model=record.groups();relative=f'assets/skins/embedded/icons/{weapon}_{variant}.png'
        output=ROOT/relative;output.parent.mkdir(parents=True,exist_ok=True)
        key=weapon+'/'+variant
        if key not in completed or not output.exists():
            image=render(ROOT/f'assets/skins/embedded/{weapon}/{variant}.glb')
            if image.getbbox() is None:raise ValueError('Empty preview: '+str(output))
            image.save(output);completed.add(key);checkpoint.write_text(json.dumps(sorted(completed)))
        resource=next_resource+index
        text=text.replace(record.group(),f'{{"{weapon}","{variant}",{model},{resource}}}')
        rc+=f'{resource} RCDATA "{relative}"\n'
        print(weapon,variant,flush=True)
    header.write_text(text);resources.write_text(rc)
    print('Generated',len(records),'missing previews')


if __name__=='__main__':main()
