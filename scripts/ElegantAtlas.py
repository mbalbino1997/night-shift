"""Pack Rocketbox face/body/hair textures into one UV atlas before FBX export.

Read original uncompressed/RLE TGA bytes (not color-managed render buffers).
Preserve source texels and alpha, with padded tile borders and one material.
"""
import math, struct, zlib
from pathlib import Path
import numpy as np

def tga(path):
    data=path.read_bytes()
    if len(data)<18:raise ValueError("Invalid TGA "+str(path))
    h=struct.unpack_from("<BBBHHBHHHHBB",data)
    ident,cmap,typ,_,_,_,_,_,w,ht,bpp,flags=h
    if cmap or typ not in (2,10) or bpp not in (24,32) or not w or not ht:
        raise ValueError(f"Unsupported original TGA: {path}, type={typ}, depth={bpp}")
    n=bpp//8; pos=18+ident
    if typ==2:
        raw=data[pos:pos+w*ht*n]
    else:
        raw=bytearray()
        while len(raw)<w*ht*n:
            packet=data[pos];pos+=1
            count=(packet&127)+1
            if packet&128:
                raw.extend(data[pos:pos+n]*count);pos+=n
            else:
                raw.extend(data[pos:pos+count*n]);pos+=count*n
    a=np.frombuffer(raw,dtype=np.uint8).reshape(ht,w,n)
    # Return bottom-up RGBA to match Blender UV coordinates.
    if flags&32:a=a[::-1]
    if flags&16:a=a[:,::-1]
    result=np.empty((ht,w,4),dtype=np.uint8)
    result[:,:,:3]=a[:,:,2::-1]
    result[:,:,3]=a[:,:,3] if n==4 else 255
    return result

def png(path, rgba):
    def chunk(kind,data):
        return struct.pack(">I",len(data))+kind+data+struct.pack(">I",zlib.crc32(kind+data)&0xffffffff)
    h,w,_=rgba.shape
    compressor=zlib.compressobj(5)
    pieces=[]
    for row in rgba[::-1]:
        pieces.append(compressor.compress(b"\0"+row.tobytes()))
    pieces.append(compressor.flush())
    path.write_bytes(b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",w,h,8,6,0,0,0))+chunk(b"IDAT",b"".join(pieces))+chunk(b"IEND",b""))

def pack(mesh, directory, out, report, bpy):
    source=list(Path(directory).rglob("*.tga"))
    material_names=[s.material.name if s.material else "" for s in mesh.material_slots]
    mapping={}
    images={}
    normals={}
    for i,name in enumerate(material_names):
        base=name.split(".")[0]
        part=base.lower().rsplit("_",1)[-1]
        if part not in ("body","head","opacity"):
            raise ValueError("Unexpected original material name: "+name)
        exact=[p for p in source if p.stem.lower()==base.lower()+"_color"]
        if not exact:
            exact=[p for p in source if p.stem.lower().endswith("_"+part+"_color")]
        if len(exact)!=1:raise ValueError(f"Ambiguous source atlas for {name}: {exact}")
        path=exact[0]
        mapping[i]=part
        images[part]=tga(path)
        normal=path.with_name(path.stem[:-6]+"_normal"+path.suffix)
        if normal.exists():
            normals[part]=tga(normal)
        report.setdefault("atlas_sources",{})[part]=str(path)
    if set(images)!={"body","head","opacity"}:
        raise ValueError("Missing original body/head/opacity image")
    # Keep opacity and all original dark strand detail. Hair and eyelashes
    # are naturally dark on this particular avatar; eliminate stray red
    # and skin-colored texels from their shared opacity atlas.
    a=images["opacity"]
    if not (a[:,:,3].min()<200 and a[:,:,3].max()>240):
        raise ValueError("Original opacity image does not contain usable alpha")
    lum=a[:,:,:3].astype(np.float32) @ np.array([.2126,.7152,.0722],dtype=np.float32)
    rgb=np.minimum(lum,95.0)
    for channel,tint in enumerate((.95,.87,.79)):
        a[:,:,channel]=np.clip(rgb*tint,0,255).astype(np.uint8)
    pad=16
    tile=2**math.ceil(math.log2(max(max(a.shape[:2]) for a in images.values())+2*pad))
    size=tile*2
    if size>8192:raise ValueError("Atlas too large")
    colors=np.zeros((size,size,4),dtype=np.uint8)
    normal_atlas=np.zeros_like(colors);normal_atlas[:]=[128,128,255,255]
    rect={}
    for part,(col,row) in {"body":(0,0),"head":(1,0),"opacity":(0,1)}.items():
        a=images[part].copy()
        h,w=a.shape[:2]
        if part!="opacity":a[:,:,3]=255
        x=col*tile+pad;y=row*tile+pad
        colors[y-pad:y+h+pad,x-pad:x+w+pad]=np.pad(a,((pad,pad),(pad,pad),(0,0)),mode="edge")
        if part in normals and normals[part].shape[:2]==(h,w):
            n=normals[part].copy();n[:,:,3]=255
            normal_atlas[y-pad:y+h+pad,x-pad:x+w+pad]=np.pad(n,((pad,pad),(pad,pad),(0,0)),mode="edge")
        rect[part]=(x,y,w,h)
    uv_layers=mesh.data.uv_layers
    if not uv_layers:raise ValueError("No UV map")
    uv=uv_layers.active_render if hasattr(uv_layers,"active_render") else uv_layers.active
    if uv is None:uv=uv_layers[0]
    # FBX exports the first UV layer. Make the remapped coordinates the
    # only UV set so the engine cannot select an unrelated channel.
    uv_values=[tuple(item.uv) for item in uv.data]
    mapped=[None]*len(uv_values)
    counts={}
    for poly in mesh.data.polygons:
        part=mapping[poly.material_index]
        counts[part]=counts.get(part,0)+1
        x,y,w,h=rect[part]
        for j in poly.loop_indices:
            u,v=uv_values[j]
            if not (-.01<=u<=1.01 and -.01<=v<=1.01):
                raise ValueError("Original atlas contains tiled UVs; cannot safely pack")
            u=max(0,min(1,u));v=max(0,min(1,v))
            mapped[j]=((x+.5+u*(w-1))/size,(y+.5+v*(h-1))/size)
    if any(v is None for v in mapped):raise ValueError("Missing UV loops")
    for layer in list(uv_layers):uv_layers.remove(layer)
    layer=uv_layers.new(name="ElegantAtlasUV")
    layer.active_render=True
    for j,value in enumerate(mapped):layer.data[j].uv=value
    mesh.data.materials.clear()
    mesh.data.materials.append(bpy.data.materials.new("ElegantUnifiedAtlas"))
    for poly in mesh.data.polygons:poly.material_index=0
    png(out/"ElegantColor.png",colors)
    png(out/"ElegantNormal.png",normal_atlas)
    report["atlas_size"]=size
    report["atlas_polygons"]=counts
    report["atlas_rects"]=rect
    report["atlas_material_count"]=len(mesh.data.materials)
