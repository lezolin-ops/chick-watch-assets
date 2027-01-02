from PIL import Image, ImageDraw, ImageFilter
import numpy as np, os, sys, json, shutil, hashlib
sys.path.insert(0,'/workspace/boss_cutout')
sys.path.insert(0,'/workspace/boss_art')
sys.path.insert(0,'/workspace/boss_art/stage2_master/work')
from cutout import propagate_color

RAW='/workspace/boss_art/raw_masters/'
os.makedirs(RAW+'originals',exist_ok=True)
scope={}
code=open(RAW+'archive_stage1_raw.py').read()
exec(code[:code.index('manifest={}')],scope)
cut=scope['cut']
runlen=scope['runlen_components']

W='/workspace/boss_art/stage2_master/work/'
manifest={}
def archive(key,im,source,note='',extra=None):
 im=im.convert('RGBA')
 bb=im.getchannel('A').getbbox()
 crop=im.crop(bb)
 if max(crop.size)>1024: raise ValueError((key,crop.size))
 out=Image.new('RGBA',(1024,1024),(0,0,0,0))
 off=((1024-crop.width)//2,(1024-crop.height)//2)
 out.paste(crop,off)
 name='stage2_chick_'+key+'_raw'
 path=RAW+name+'.png'
 out.save(path)
 entry={'path':path,'source':source,'native_crop':[int(x) for x in bb],'offset':list(off),'content_size':list(crop.size),'archive_size':[1024,1024],'resampled':False,'note':note}
 if source.lower().endswith(('.jpg','.png')):
  orig=RAW+'originals/'+name+'_original'+os.path.splitext(source)[1]
  shutil.copy2(source,orig)
  entry['original_copy']=orig
 if extra: entry.update(extra)
 manifest[name]=entry
 print(name,crop.size,flush=True)
 return out

def save_json():
 for n,e in manifest.items():
  e['sha256']=hashlib.sha256(open(e['path'],'rb').read()).hexdigest()
 json.dump(manifest,open(RAW+'stage2_chick_manifest.json','w'),indent=2)

if __name__=='__main__':
 p='/workspace/boss_art/chick_stage2_generated_source.jpg'
 archive('idle',cut(Image.open(p).crop((0,140,290,540))),p,extra={'source_crop':[0,140,290,540]})
 existing=[
 ('crouch_attack','crouch',(95,145,405,515)),
 ('crouch_ultimate','crouch',(490,145,780,520)),
 ('guard_1','guard',(335,150,635,510)),
 ('guard_2','guard',(660,145,965,510)),
 ('guard_3','guard',(985,150,1220,510)),
 ]
 for key,kind,box in existing:
  p=W+kind+'_gen.jpg'
  archive(key,cut(Image.open(p).crop(box)),p,extra={'source_crop':list(box)})
 p=W+'sweep_gen.jpg'
 archive('ultimate_4',cut(Image.open(p)),p)
 gen=json.load(open('/workspace/stage2_hd_work/generated.json'))
 for key,p in gen.items():
  if key=='attack_2':
   # Preserve detached translucent speed streaks as transparent blue streaks.
   im=Image.open(p).convert('RGB')
   rgb=np.asarray(im).astype(np.float32)
   h,w=rgb.shape[:2]
   base=np.array(cut(im))
   # Main body is cut from the image; reconstruct motion trail behind its rear half.
   out=base.copy()
   yy,xx=np.mgrid[:h,:w]
   dist=255-rgb.min(2)
   trail=(xx<w*.43)&(dist>8)
   # Identify body by retaining solid yellow/orange and strongly chromatic feathers.
   chroma=rgb.max(2)-rgb.min(2)
   solid=(chroma>65)&(rgb.max(2)>80)
   # Close small gaps inside the body.
   body=np.zeros((h,w),bool)
   body[base[:,:,3]>180]=True
   # Remove faint trail components from body selection using chroma.
   strong=body & ((chroma>55)|(rgb.max(2)<160))
   lab=runlen(strong,8)
   counts=np.bincount(lab.ravel());counts[0]=0
   main=lab==int(counts.argmax())
   # Fill internal holes in main character.
   holes=runlen(~main,4)
   border=set(np.unique(np.concatenate([holes[0],holes[-1],holes[:,0],holes[:,-1]])).tolist())
   fill=~np.isin(holes,list(border))
   main=main|fill
   md=np.asarray(Image.fromarray(np.uint8(main)*255).filter(ImageFilter.MaxFilter(7)))>0
   fg=base[:,:,3]>0
   character=md&fg
   # Recover faint motion lines independently.
   col=np.array([76,157,190],np.float32)
   v=255-col
   alpha=np.clip(np.sum((255-rgb)*v,2)/np.sum(v*v),0,1)
   alpha[alpha<.035]=0
   zone=(xx<w*.48)&(yy>h*.12)&(yy<h*.60)&~character
   out[:]=0
   out[character]=base[character]
   out[zone,:3]=col.astype(np.uint8)
   out[zone,3]=np.uint8(np.round(alpha[zone]*255))
   out[out[:,:,3]==0]=0
   archive(key,Image.fromarray(out,'RGBA'),p,'Newly generated high-resolution replacement; motion streaks extracted from white background.')
  else:
   archive(key,cut(Image.open(p)),p,'Newly generated high-resolution replacement.')
 save_json()
