"""Read the pinned Rocketbox binary FBX, preserving original polygon UVs, skin and morphs.
Independent of Blender/Unreal material and UV import. Python standard library only.
"""
import hashlib, json, math, struct, zlib
from pathlib import Path

SOURCE_HASHES={
 "Export/Business_Male_01_facial.fbx":"8dd2c923eeb469b84cdc988142cbca4bdfe6876e",
 "Textures/m005_body_color.tga":"3ae157b9ee900809770d4754cc7fd5ccefbbe106",
 "Textures/m005_head_color.tga":"25473b6a8daf5b92f13be239ac6c758c41e9b466",
 "Textures/m005_opacity_color.tga":"85521bcee9b307ca431fdad86926e997ce7d3e0a",
}
def check(path, expected):
    data=path.read_bytes()
    actual=hashlib.sha1(b"blob "+str(len(data)).encode()+b"\0"+data).hexdigest()
    if actual!=expected:raise ValueError(f"Original source mismatch: {path.name}: {actual}")
    return data

def parse(data):
    if not data.startswith(b"Kaydara FBX Binary  \x00\x1a\x00"):raise ValueError("Not a binary FBX")
    version=struct.unpack_from("<I",data,23)[0]
    if version!=7700:raise ValueError(f"Unexpected FBX version {version}")
    pos=27
    def take(fmt):
        nonlocal pos
        value=struct.unpack_from("<"+fmt,data,pos)
        pos+=struct.calcsize("<"+fmt)
        return value[0] if len(value)==1 else value
    def property_():
        nonlocal pos
        kind=chr(take("B"))
        if kind in "SR":
            size=take("I");raw=data[pos:pos+size];pos+=size
            return raw.decode("utf-8",errors="replace") if kind=="S" else raw
        if kind in "LI DFCY".replace(" ",""):
            return take({"L":"q","I":"i","D":"d","F":"f","C":"B","Y":"h"}[kind])
        if kind in "fdlibc":
            count,encoding,size=take("III");raw=data[pos:pos+size];pos+=size
            fmt={"f":"f","d":"d","l":"q","i":"i","b":"B","c":"B"}[kind]
            if encoding==1:raw=zlib.decompress(raw)
            elif encoding!=0:raise ValueError("Unknown compression")
            if len(raw)!=count*struct.calcsize("<"+fmt):raise ValueError("Array length mismatch")
            return struct.unpack("<"+str(count)+fmt,raw)
        raise ValueError(f"Unknown FBX property {kind}")
    def node():
        nonlocal pos
        end,n,_=take("QQQ");length=take("B")
        if not end:return None
        name=data[pos:pos+length].decode("ascii");pos+=length
        props=[property_() for _ in range(n)]
        children=[]
        while pos<end-25:
            child=node()
            if child is None:break
            children.append(child)
        pos=end
        return (name,props,children)
    roots=[]
    while pos<len(data)-25:
        x=node()
        if x is None:break
        roots.append(x)
    return roots
def child(node,name):return next(x for x in node[2] if x[0]==name)
def field(node,name):return child(node,name)[1][0]
def triples(values):return list(zip(values[0::3],values[1::3],values[2::3]))
def name(node):return node[1][1].split("\0")[0]
def require(ok,msg):
    if not ok:raise ValueError(msg)

def source_data(folder):
    raw=check(folder/"Export/Business_Male_01_facial.fbx",SOURCE_HASHES["Export/Business_Male_01_facial.fbx"])
    roots=parse(raw)
    objects=next(n[2] for n in roots if n[0]=="Objects")
    connections=[n[1] for n in next(n[2] for n in roots if n[0]=="Connections")]
    ids={n[1][0]:n for n in objects}
    meshes=[n for n in objects if n[0]=="Geometry" and n[1][2]=="Mesh"]
    require(len(meshes)==1,"Expected the verified single facial mesh")
    g=meshes[0]
    vertex=triples(field(g,"Vertices"))
    polygons=field(g,"PolygonVertexIndex")
    material=field(child(g,"LayerElementMaterial"),"Materials")
    uv_layer=child(g,"LayerElementUV");normal_layer=child(g,"LayerElementNormal")
    require(field(uv_layer,"MappingInformationType")=="ByPolygonVertex" and field(uv_layer,"ReferenceInformationType")=="IndexToDirect","Unexpected UV mapping")
    require(field(normal_layer,"MappingInformationType")=="ByPolygonVertex" and field(normal_layer,"ReferenceInformationType")=="Direct","Unexpected normal mapping")
    uv=field(uv_layer,"UV");uv_index=field(uv_layer,"UVIndex")
    normals=triples(field(normal_layer,"Normals"))
    require(len(vertex)==3925 and len(material)==7435 and len(polygons)==22305,"Source geometry changed")
    require(len(uv_index)==len(polygons)==len(normals),"Corner arrays differ")
    mesh_model=next(c[2] for c in connections if c[1]==g[1][0] and ids.get(c[2],("",))[0]=="Model")
    slots=[name(ids[c[1]]) for c in connections if c[2]==mesh_model and ids.get(c[1],("",))[0]=="Material"]
    require(slots==["m005_body","m005_head","m005_opacity"],f"Unexpected original material order: {slots}")
    counts=[material.count(i) for i in range(3)]
    require(counts==[4122,2928,385],f"Unexpected material face counts: {counts}")
    bone=[]
    weights=[[] for _ in vertex]
    for cluster in objects:
        if cluster[0]!="Deformer" or cluster[1][2]!="Cluster":continue
        model=next(ids[c[1]] for c in connections if c[2]==cluster[1][0] and ids.get(c[1],("",))[0]=="Model")
        link=field(cluster,"TransformLink")
        # FBX bind matrices use Y-up; the geometry is local Z-up, front -Y.
        bind=(link[12],-link[14],link[13])
        b=len(bone);bone.append((name(model),bind))
        ix=field(cluster,"Indexes");w=field(cluster,"Weights")
        require(len(ix)==len(w),"Skin cluster index/weight mismatch")
        for i,v in zip(ix,w):
            require(0<=i<len(vertex) and math.isfinite(v) and v>=0,"Invalid skin influence")
            if v>1e-7:weights[i].append((b,v))
    require(len(bone)==80,"Expected all 80 original skin clusters")
    for i,inf in enumerate(weights):
        total=sum(v for _,v in inf)
        require(inf and len(inf)<=16 and .98<total<1.02,f"Invalid weights on vertex {i}: {total}")
        weights[i]=[(b,v/total) for b,v in inf]
    shapes=[]
    for key in ("AK_09_EyeBlinkLeft","AK_10_EyeBlinkRight","AK_44_MouthSmileLeft","AK_45_MouthSmileRight","AK_25_JawOpen","AK_01_BrowDownLeft","AK_02_BrowDownRight","AK_03_BrowInnerUp","AK_32_MouthFunnel","AK_38_MouthPucker"):
        shape=next(n for n in objects if n[0]=="Geometry" and n[1][2]=="Shape" and name(n)==key)
        ix=field(shape,"Indexes");delta=triples(field(shape,"Vertices"))
        require(len(ix)==len(delta),"Morph length mismatch")
        result=[(0.,0.,0.)]*len(vertex)
        for i,d in zip(ix,delta):
            require(0<=i<len(vertex) and all(math.isfinite(x) and abs(x)<15 for x in d),"Unexpected non-delta morph")
            result[i]=d
        require(max(math.sqrt(sum(x*x for x in d)) for d in result)>.05,"Empty facial morph "+key)
        shapes.append(result)
    corners=[]
    for k,m in enumerate(material):
        require(m in (0,1,2),"Invalid material index")
        for j in range(3):
            i=k*3+j;v=polygons[i]
            require((v<0)==(j==2),"Expected triangles")
            if v<0:v=-v-1
            q=uv_index[i]
            require(0<=v<len(vertex) and 0<=2*q+1<len(uv),"Bad corner index")
            u,t=uv[2*q:2*q+2]
            require(0<=u<=1 and 0<=t<=1,"Invalid source UV")
            corners.append((m,v,u,1-t,normals[i]))
    return vertex,bone,weights,shapes,corners,counts

def write_mesh(folder,out):
    vertex,bone,weights,shapes,corners,counts=source_data(folder)
    path=out/"elegant-source.bin"
    with path.open("wb") as stream:
        stream.write(b"NSRAW008")
        stream.write(struct.pack("<III",len(vertex),len(bone),len(corners)))
        for n,b in bone:
            s=n.encode("utf-8");stream.write(struct.pack("<I",len(s)));stream.write(s);stream.write(struct.pack("<3f",*b))
        for i,v in enumerate(vertex):
            stream.write(struct.pack("<33f",*v,*(x for shape in shapes for x in shape[i])))
            stream.write(struct.pack("<I",len(weights[i])))
            for b,w in weights[i]:stream.write(struct.pack("<If",b,w))
        for m,v,u,t,n in corners:stream.write(struct.pack("<II5f",m,v,u,t,*n))
    return {"vertices":len(vertex),"triangles":len(corners)//3,"bones":len(bone),"material_faces":counts,"morphs":["EyeBlinkLeft","EyeBlinkRight","MouthSmileLeft","MouthSmileRight","JawOpen","BrowDownLeft","BrowDownRight","BrowInnerUp","MouthFunnel","MouthPucker"],"max_influences":max(map(len,weights))}

def tga_to_png(path,out,expected):
    data=check(path,expected)
    ident,cmap,typ,_,_,_,_,_,w,h,bpp,flags=struct.unpack_from("<BBBHHBHHHHBB",data)
    require(typ==2 and cmap==0 and bpp in (24,32),"Unexpected verified TGA format")
    channels=bpp//8;start=18+ident
    require(len(data)>=start+w*h*channels,"Truncated TGA")
    raw=memoryview(data)[start:start+w*h*channels]
    def chunk(t,b):return struct.pack(">I",len(b))+t+b+struct.pack(">I",zlib.crc32(t+b)&0xffffffff)
    compressor=zlib.compressobj(5);parts=[]
    for y in range(h):
        sy=y if flags&32 else h-1-y
        row=bytearray(raw[sy*w*channels:(sy+1)*w*channels])
        row[0::channels],row[2::channels]=row[2::channels],row[0::channels]
        if flags&16:row=bytearray(b"".join(row[i:i+channels] for i in range(len(row)-channels,-1,-channels)))
        parts.append(compressor.compress(b"\0"+row))
    parts.append(compressor.flush())
    out.write_bytes(b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",w,h,8,6 if channels==4 else 2,0,0,0))+chunk(b"IDAT",b"".join(parts))+chunk(b"IEND",b""))
    return {"width":w,"height":h,"channels":channels}

def prepare(folder,out):
    out.mkdir(parents=True,exist_ok=True)
    report=write_mesh(folder,out)
    for part in ("body","head","opacity"):
        rel=f"Textures/m005_{part}_color.tga"
        report[part]=tga_to_png(folder/rel,out/(part+".png"),SOURCE_HASHES[rel])
    (out/"source-report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
    return report
