"""Generate a small, self-contained glTF rig with two looping clips."""
import base64
import json
import math
import struct
from pathlib import Path

blob = bytearray()
views = []
accessors = []

def stream(values, kind, fmt="f", **extra):
    start = len(blob)
    blob.extend(struct.pack("<" + fmt * len(values), *values))
    views.append(dict(buffer=0, byteOffset=start, byteLength=len(blob) - start))
    size = {"SCALAR":1, "VEC3":3, "VEC4":4, "MAT4":16}[kind]
    accessors.append(dict(bufferView=len(views)-1, componentType=5126 if fmt=="f" else 5121,
                          count=len(values)//size, type=kind, **extra))
    return len(accessors)-1

verts, joints, weights = [], [], []
for y in range(6):
    for side in range(6):
        for dy, dx in [(0,0),(1,0),(1,1),(0,0),(1,1),(0,1)]:
            f=(y+dy)/6
            angle=(side+dx)*math.pi/3
            r=.34-.23*f
            verts.extend([r*math.cos(angle), f*2.4, r*math.sin(angle)])
            joints.extend([0,1,0,0])
            influence=max(0,min(1,(f-.3)*2.5))
            weights.extend([1-influence,influence,0,0])
p=stream(verts,"VEC3",min=[-.34,0,-.34],max=[.34,2.4,.34])
j=stream(joints,"VEC4","B")
w=stream(weights,"VEC4")
identity=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]
offset=identity.copy()
offset[13]=-1
ibm=stream(identity+offset,"MAT4")
t=stream([0,1,2,3,4],"SCALAR",min=[0],max=[4])
animations=[]
for name,axis in [("Sway",2),("Bend",0)]:
    values=[]
    for a in [0,.5,0,-.5,0]:
        q=[0,0,0,math.cos(a)]
        q[axis]=math.sin(a)
        values.extend(q)
    rot=stream(values,"VEC4")
    animations.append(dict(name=name,samplers=[dict(input=t,output=rot)],
                           channels=[dict(sampler=0,target=dict(node=2,path="rotation"))]))
doc=dict(asset=dict(version="2.0"),scene=0,scenes=[dict(nodes=[0,1])],
         nodes=[dict(mesh=0,skin=0),dict(children=[2]),dict(translation=[0,1,0])],
         meshes=[dict(primitives=[dict(attributes=dict(POSITION=p,JOINTS_0=j,WEIGHTS_0=w))])],
         skins=[dict(joints=[1,2],inverseBindMatrices=ibm)],animations=animations,
         accessors=accessors,bufferViews=views,buffers=[dict(byteLength=len(blob),
         uri="data:application/octet-stream;base64,"+base64.b64encode(blob).decode())])
Path("assets/Sway.gltf").write_text(json.dumps(doc,indent=2))
