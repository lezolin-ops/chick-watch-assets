from PIL import Image, ImageDraw, ImageFilter
import numpy as np, json, os, sys, hashlib, math

RAW='/workspace/boss_art/raw_masters/'
OUT='/workspace/boss_art/hd_2x_master/'
sys.path.insert(0,'/workspace/boss_art/stage2_master/work')
sys.path.insert(0,'/workspace/boss_cutout')
from cutout import propagate_color

SPEC=[
 ('stage2_idle_8f',8),
 ('stage2_guard_4f',4),
 ('stage2_attack_6f',6),
 ('stage2_ultimate_6f',6),
 ('stage2_vfx_parry_ring_4f',4),
 ('stage2_vfx_cyan_slash_4f',4),
]

def clean(im,threshold=3):
 a=np.array(im.convert('RGBA'))
 a[a[:,:,3]<threshold]=0
 a[a[:,:,3]==0,:3]=0
 return Image.fromarray(a,'RGBA')

def resize(im,size):
 size=(int(round(size[0])),int(round(size[1])))
 a=np.asarray(im.convert('RGBA')).astype(np.float32)/255
 al=a[:,:,3]
 def rs(ch):
  return np.asarray(Image.fromarray(np.ascontiguousarray(ch,dtype=np.float32),'F').resize(size,Image.Resampling.LANCZOS))
 A=np.clip(rs(al),0,1)
 P=np.stack([rs(a[:,:,c]*al) for c in range(3)],2)
 rgb=np.clip(P/np.maximum(A[:,:,None],1e-6),0,1)
 out=np.dstack([rgb,A])
 return clean(Image.fromarray(np.uint8(np.clip(out,0,1)*255+.5),'RGBA'))

def defringe(im):
 a=np.array(im.convert('RGBA'))
 rgb=a[:,:,:3].astype(np.float32);al=a[:,:,3]
 neutral=(al>0)&(al<245)&(rgb.min(2)>175)&((rgb.max(2)-rgb.min(2))<90)
 pale=(al>0)&(al<220)&(rgb[:,:,0]>200)&(rgb[:,:,1]>200)&(rgb[:,:,2]>200)
 bad=neutral|pale
 if bad.any():
  known=(al>=245)&~bad
  ref,ok=propagate_color(rgb,known,12)
  use=bad&ok
  a[use,:3]=np.uint8(np.clip(ref[use],0,255))
  a[bad&~ok]=0
 return clean(Image.fromarray(a,'RGBA'))

def load(k):
 im=Image.open(RAW+'stage2_chick_'+k+'_raw.png').convert('RGBA')
 return im.crop(im.getchannel('A').getbbox())

manifest=json.load(open(RAW+'stage2_chick_manifest.json'))

# Render original procedural effects directly at native high resolution.
import vfx
vfx.SS=8
vfx.N=1024
for kind,fn in [('parry_ring',vfx.parry_frame),('cyan_slash',vfx.slash_frame)]:
 for i in range(4):
  im=clean(fn(i),2)
  name=f'stage2_chick_vfx_{kind}_{i}_raw'
  path=RAW+name+'.png'
  im.save(path)
  manifest[name]={'path':path,'source':'/workspace/boss_art/stage2_master/work/vfx.py','content_size':[im.getbbox()[2]-im.getbbox()[0],im.getbbox()[3]-im.getbbox()[1]],'archive_size':list(im.size),'resampled':False,'note':'Procedural effect rendered directly at 1024x1024.','sha256':hashlib.sha256(open(path,'rb').read()).hexdigest()}

mapping={
 'stage2_idle_8f':['idle']*5+['blink_half','blink','idle'],
 'stage2_guard_4f':['crouch_attack','guard_1','guard_2','guard_3'],
 'stage2_attack_6f':['crouch_attack','attack_1','attack_2','attack_3','attack_4','attack_5'],
 'stage2_ultimate_6f':['crouch_ultimate','ultimate_1','ultimate_2','ultimate_3','ultimate_4','ultimate_5'],
}
for n,keys in mapping.items():
 for i,k in enumerate(keys):
  e=manifest['stage2_chick_'+k+'_raw']
  uses=e.setdefault('used_by',[])
  u=f'{n}:f{i}'
  if u not in uses:uses.append(u)
json.dump(manifest,open(RAW+'stage2_chick_manifest.json','w'),indent=2)

def old_box(n,i):
 im=Image.open('/workspace/boss_art/stage2_master/'+n+'.png').convert('RGBA')
 c=im.height
 return im.crop((i*c,0,(i+1)*c,c)).getchannel('A').point(lambda v:255 if v>12 else 0).getbbox()

MARGIN=14
BASE=304 # exclusive bottom; same as original 152

def place(src,height,cx,bottom=BASE,maxwidth=320-2*MARGIN,maxheight=None):
 scale=height/src.height
 scale=min(scale,maxwidth/src.width)
 if maxheight is not None:scale=min(scale,maxheight/src.height)
 w=max(1,int(round(src.width*scale)));h=max(1,int(round(src.height*scale)))
 small=resize(src,(w,h))
 x=int(round(cx-w/2))
 x=max(MARGIN,min(320-MARGIN-w,x))
 y=int(bottom-h)
 if y<MARGIN:raise ValueError(('top margin',w,h,x,y))
 cell=Image.new('RGBA',(320,320),(0,0,0,0))
 cell.alpha_composite(small,(x,y))
 return defringe(cell)

def smooth(e0,e1,x):
 t=np.clip((x-e0)/(e1-e0),0,1)
 return t*t*(3-2*t)

def sample(a,sx,sy):
 h,w=a.shape[:2]
 x0=np.floor(sx).astype(int);y0=np.floor(sy).astype(int)
 fx=(sx-x0)[...,None];fy=(sy-y0)[...,None]
 def get(x,y):
  valid=(x>=0)&(x<w)&(y>=0)&(y<h)
  p=a[np.clip(y,0,h-1),np.clip(x,0,w-1)]
  return p*valid[...,None]
 return (get(x0,y0)*(1-fx)*(1-fy)+get(x0+1,y0)*fx*(1-fy)+get(x0,y0+1)*(1-fx)*fy+get(x0+1,y0+1)*fx*fy)

def build_idle():
 frames=[]
 BODY=np.array([0.,1.6,3.,3.6,3.1,1.9,.8,.15])
 lag=np.array([BODY[(i-1)%8] for i in range(8)])
 flutter=np.array([0.,-.3,-.9,-1.3,-1.,-.4,.2,.3])
 S=4
 yy,xx=np.mgrid[:160*S,:160*S].astype(np.float32)
 x=xx/S;y=yy/S
 cache={}
 for k in ['idle','blink_half','blink']:
  src=Image.open(RAW+'stage2_chick_'+k+'_raw.png').convert('RGBA')
  bb=Image.open(RAW+'stage2_chick_idle_raw.png').getchannel('A').getbbox()
  src=src.crop(bb)
  h=138;w=src.width*h/src.height
  small=resize(src,(w*S,h*S))
  cell=Image.new('RGBA',(160*S,160*S),(0,0,0,0))
  # Match the original idle's body/feet center.
  px=int(round((78-w/2)*S));py=(152-h)*S
  cell.alpha_composite(small,(px,py))
  arr=np.asarray(cell).astype(np.float32)/255
  arr[:,:,:3]*=arr[:,:,3:4]
  cache[k]=arr
 for f,k in enumerate(mapping['stage2_idle_8f']):
  b=BODY[f]
  dy=b*(1-smooth(124,143,y))
  crest=(1-smooth(36,47,y))*smooth(40,50,x)*(1-smooth(92,106,x))
  dy+=(lag[f]-b)*crest*.9
  dx=(lag[f]-b)*crest*.35
  tail=(1-smooth(44,58,x))*smooth(86,96,y)*(1-smooth(122,132,y))
  dy+=(lag[f]-b)*tail
  tip=smooth(98,106,x)*(1-smooth(116,124,x))*smooth(108,116,y)*(1-smooth(132,138,y))
  dy+=flutter[f]*tip
  p=sample(cache[k],xx-dx*S,yy+dy*S)
  al=p[:,:,3:4]
  rgb=np.clip(p[:,:,:3]/np.maximum(al,1e-6),0,1)
  im=Image.fromarray(np.uint8(np.clip(np.concatenate([rgb,al],2),0,1)*255+.5),'RGBA')
  frames.append(defringe(resize(im,(320,320))))
 return frames

def edge_fade(im,m=14):
 a=np.array(im).astype(np.float32)
 y,x=np.mgrid[:320,:320]
 d=np.minimum(np.minimum(x,319-x),np.minimum(y,319-y))
 a[:,:,3]*=smooth(m-1,m+7,d)
 return clean(Image.fromarray(np.uint8(np.clip(a,0,255)+.5),'RGBA'))

def effect_solid_alpha():
 pass

all_frames={}
all_frames['stage2_idle_8f']=build_idle()

for n in ['stage2_guard_4f','stage2_attack_6f','stage2_ultimate_6f']:
 frames=[]
 for i,k in enumerate(mapping[n]):
  src=load(k)
  ob=old_box(n,i)
  cx=(ob[0]+ob[2]) #  (left+right)/2 * 2
  height=(ob[3]-ob[1])*2
  bottom=BASE
  if n=='stage2_ultimate_6f':
   # Preserve the original airborne clearance for the ultimate.
   bottoms=[304,294,292,292,292,296]
   bottom=bottoms[i]
   if i in [1,2,3]:height=274 if i==1 else 276
   if i==4:height=260
   if i==5:height=264
  else:
   if k=='crouch_attack':height=276
   elif n=='stage2_guard_4f':height=278
   elif n=='stage2_attack_6f':height=274 if i==2 else 278
  if n=='stage2_ultimate_6f' and i==0:height=276
  maxwidth=320-2*MARGIN
  if n=='stage2_ultimate_6f' and i==4:
   maxwidth=268;cx=150
  fr=place(src,min(height,bottom-MARGIN),cx,bottom,maxwidth=maxwidth)
  if n=='stage2_ultimate_6f' and i in [2,3,4]:
   strength=[0,0,115,105,90][i]
   mask=fr.getchannel('A').filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(5))
   glow=Image.new('RGBA',(320,320),(76,190,207,0))
   glow.putalpha(mask.point(lambda v:int(v*strength/255)))
   glow=edge_fade(glow)
   glow.alpha_composite(fr)
   fr=glow
  if n=='stage2_ultimate_6f' and i==4:
   slash=Image.open(RAW+'stage2_chick_vfx_cyan_slash_1_raw.png').convert('RGBA')
   slash=slash.crop(slash.getbbox())
   slash=resize(slash,(48,112))
   fr.alpha_composite(slash,(252,180))
  frames.append(fr)
 all_frames[n]=frames

for n,kind in [('stage2_vfx_parry_ring_4f','parry_ring'),('stage2_vfx_cyan_slash_4f','cyan_slash')]:
 all_frames[n]=[edge_fade(resize(Image.open(RAW+f'stage2_chick_vfx_{kind}_{i}_raw.png'),(320,320)),12) for i in range(4)]

# Remove faint antialiasing residue one pixel below the grounded baseline.
for n in ['stage2_idle_8f','stage2_guard_4f','stage2_attack_6f']:
 for fidx,f in enumerate(all_frames[n]):
  a=np.array(f)
  a[BASE:]=0
  all_frames[n][fidx]=clean(Image.fromarray(a,'RGBA'))

os.makedirs(OUT+'watch_1x',exist_ok=True)
os.makedirs(OUT+'canvas_upload',exist_ok=True)
layout={}
for n,count in SPEC:
 fs=all_frames[n]
 rows=count//2
 grid=Image.new('RGBA',(640,320*rows),(0,0,0,0))
 watch=Image.new('RGBA',(160*count,160),(0,0,0,0))
 for i,f in enumerate(fs):
  f=clean(f)
  grid.paste(f,((i%2)*320,(i//2)*320))
  watch.paste(resize(f,(160,160)),(i*160,0))
 grid.save(OUT+n+'_2x.png',optimize=True)
 grid.save(OUT+'canvas_upload/'+n+'.png',optimize=True)
 watch.save(OUT+'watch_1x/'+n+'.png',optimize=True)
 layout[n]={'cols':2,'rows':rows,'cell':[320,320],'master':n+'_2x.png','canvas_upload':'canvas_upload/'+n+'.png','watch_1x':'watch_1x/'+n+'.png'}
 print(n,grid.size,'watch',watch.size)
json.dump(layout,open(OUT+'stage2_chick_layout.json','w'),indent=2)
