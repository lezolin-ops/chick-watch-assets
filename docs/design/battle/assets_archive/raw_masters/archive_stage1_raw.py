from PIL import Image, ImageDraw, ImageFilter
import numpy as np, os, sys, json, shutil
sys.path.insert(0,'/workspace/boss_cutout')
from cutout import propagate_color

RAW='/workspace/boss_art/raw_masters/'
S='/workspace/boss_art/stage1_painted_master/src/'
G='/cursor/stores/user/grok-bot/agents/090e23ac-020f-448e-b03b-abe9c3b5a8ba/assets/'
os.makedirs(RAW+'originals',exist_ok=True)

def runlen_components(mask, neighbors=4):
    # Fast row-run connected components.
    h,w=mask.shape
    parent=[0]
    def find(x):
        while parent[x]!=x:
            parent[x]=parent[parent[x]]
            x=parent[x]
        return x
    def union(a,b):
        a=find(a);b=find(b)
        if a!=b: parent[max(a,b)]=min(a,b)
    runs=[];prev=[]
    pad=0 if neighbors==4 else 1
    for y in range(h):
        row=np.empty(w+2,np.int8);row[0]=0;row[-1]=0;row[1:-1]=mask[y]
        d=np.diff(row)
        starts=np.flatnonzero(d==1); ends=np.flatnonzero(d==-1)
        cur=[]; j=0
        for a,b in zip(starts.tolist(),ends.tolist()):
            k=len(parent);parent.append(k)
            while j<len(prev) and prev[j][1]+pad<=a: j+=1
            q=j
            while q<len(prev) and prev[q][0]<b+pad:
                union(k,prev[q][2]);q+=1
            cur.append((a,b,k));runs.append((y,a,b,k))
        prev=cur
    lab=np.zeros((h,w),np.int32)
    for y,a,b,k in runs: lab[y,a:b]=find(k)
    return lab

def cut(im):
    rgb=np.asarray(im.convert('RGB')).astype(np.float32)
    h,w=rgb.shape[:2]
    bgcol=np.median(np.concatenate([rgb[0],rgb[-1],rgb[:,0],rgb[:,-1]]),axis=0)
    dist=np.abs(rgb-bgcol).max(2)
    chroma=rgb.max(2)-rgb.min(2)
    near=(dist<45)&(chroma<40)
    lab=runlen_components(near)
    border=set(np.unique(np.concatenate([lab[0],lab[-1],lab[:,0],lab[:,-1]])).tolist())-{0}
    bg=np.isin(lab,list(border))
    # Remove enclosed pure-white gaps between legs/wings, preserving darker eye highlights surrounded by pupils.
    counts=np.bincount(lab.ravel())
    for k in np.flatnonzero(counts>12):
        if k==0 or k in border: continue
        ys,xs=np.where(lab==k)
        if ys.mean()>h*.60 and np.mean(dist[ys,xs])<15 and np.mean(chroma[ys,xs])<22:
            bg[ys,xs]=True

    # Keep only largest foreground component.
    fl=runlen_components(~bg,8)
    fc=np.bincount(fl.ravel());fc[0]=0
    main=int(fc.argmax())
    bg |= fl!=main

    fg=~bg
    bgi=Image.fromarray(np.uint8(bg)*255)
    band=(np.asarray(bgi.filter(ImageFilter.MaxFilter(5)))>0)&fg
    core=fg & ~(np.asarray(bgi.filter(ImageFilter.MaxFilter(7)))>0)
    ref,known=propagate_color(rgb,core,8)
    # Estimate alpha along the boundary from the interior outline color.
    v=bgcol-ref
    c=bgcol-rgb
    alpha=np.ones((h,w),np.float32)
    proj=np.sum(c*v,2)/np.maximum(np.sum(v*v,2),1)
    est=np.clip(proj,0,1)
    alpha[band]=np.where(known[band],est[band],1)
    # Only reduce alpha for boundary pixels that are lighter and less saturated than interior.
    lighter=rgb.mean(2)>ref.mean(2)+12
    alpha[band&~lighter]=1
    alpha[bg]=0
    alpha[alpha<.04]=0
    out=rgb.copy()
    partial=(alpha>0)&(alpha<.98)
    use=partial&known
    out[use]=ref[use]
    rgba=np.dstack([np.clip(out,0,255),alpha*255]).round().astype(np.uint8)
    rgba[alpha==0]=0
    return Image.fromarray(rgba,'RGBA')

manifest={}
def archive(name,im,source,derived=False):
    im=im.convert('RGBA')
    bb=im.getchannel('A').getbbox()
    crop=im.crop(bb)
    if crop.width>1024 or crop.height>1024:
        raise ValueError((name,crop.size))
    out=Image.new('RGBA',(1024,1024),(0,0,0,0))
    off=((1024-crop.width)//2,(1024-crop.height)//2)
    out.paste(crop,off)
    out.save(RAW+name+'.png')
    ext=os.path.splitext(source)[1]
    orig=RAW+'originals/'+name+'_original'+ext
    shutil.copy2(source,orig)
    manifest[name]={'source':source,'original_copy':orig,'native_crop':list(bb),'offset':list(off),'content_size':list(crop.size),'archive_size':[1024,1024],'resampled':False}
    return out

new={
 'stage1_chick_idle_raw':G+'0d1e13c8a54a24ff87be70440464859a33de7b26074b7d04c3180fbbf6110f4c.jpg',
 'stage1_chick_guard_open_raw':G+'5cb4b3bbda6838f2aff649ade3a89719da5bbca347c76d5c70b1fff3d74d2c73.jpg',
}
for n,p in new.items():
    archive(n,cut(Image.open(p)),p)

existing={
 'stage1_chick_guard_raw':('/workspace/guard_v2/gen_c_cut.png','/workspace/guard_v2/gen_c.jpg'),
 'stage1_chick_attack_raw':(S+'chick_attack.png',S+'chick_attack_src.jpg'),
 'stage1_chick_hurt_raw':(S+'chick_hurt.png',S+'chick_hurt_src.jpg'),
 'beetle_idle_raw':(S+'beetle_idle.png','/workspace/beetle_painted_proof/beetle_generated_painted.jpg'),
 'beetle_windup_raw':(S+'beetle_windup.png','/workspace/beetle_painted_proof/beetle_generated_painted.jpg'),
 'beetle_attack_raw':(S+'beetle_attack.png',S+'beetle_attack_src.jpg'),
 'beetle_stagger_raw':(S+'beetle_flip.png',S+'beetle_flip_src.jpg'),
}
for i in range(4):
    existing[('beetle_roll_raw' if i==0 else f'beetle_roll_{i}_raw')]=(f'/workspace/stage1_fix/roll_src_{i}.png','/workspace/stage1_fix/roll_gen.jpg')
for n,(p,o) in existing.items():
    archive(n,Image.open(p),o)
    manifest[n]['clean_cutout_source']=p

bg='/workspace/boss_art/batch2_master/work/forest_gen_a.jpg'
Image.open(bg).convert('RGB').save(RAW+'bg_forest_base_raw.png')
shutil.copy2(bg,RAW+'originals/bg_forest_base_raw_original.jpg')
manifest['bg_forest_base_raw']={'source':bg,'archive_size':list(Image.open(bg).size),'resampled':False}
json.dump(manifest,open(RAW+'stage1_manifest.json','w'),indent=2)

board=Image.new('RGB',(1600,1000),(0,0,0));d=ImageDraw.Draw(board)
names=[n for n in manifest if not n.startswith('bg_')]
for i,n in enumerate(names):
 im=Image.open(RAW+n+'.png').convert('RGBA');im=im.crop(im.getbbox());im.thumbnail((310,225))
 x=(i%5)*320;y=(i//5)*333
 board.paste(im,(x+(320-im.width)//2,y+30),im);d.text((x+5,y+5),n,fill='white')
 print(n,manifest[n]['content_size'])
board.save('/workspace/stage1_hd_work/raw_check.jpg',quality=92)
