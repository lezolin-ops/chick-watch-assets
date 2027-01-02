from PIL import Image, ImageDraw, ImageFilter
import numpy as np, json, math, os, re

RAW='/workspace/boss_art/raw_masters/'
OUT='/workspace/boss_art/hd_2x_master/'
manifest=json.load(open(RAW+'stage1_manifest.json'))

def rgba(im):
 return np.asarray(im.convert('RGBA')).astype(np.float32)/255

def premul(a):
 p=a.copy();p[:,:,:3]*=p[:,:,3:4];return p

def unpremul_img(p):
 a=np.clip(p,0,1).copy();al=a[:,:,3:4]
 a[:,:,:3]=np.where(al>1e-5,a[:,:,:3]/np.maximum(al,1e-5),0)
 out=np.uint8(np.clip(a,0,1)*255+.5)
 out[out[:,:,3]==0,:3]=0
 return Image.fromarray(out,'RGBA')

# Derive blink at archived native resolution.
idle_im=Image.open(RAW+'stage1_chick_idle_raw.png').convert('RGBA')
a=np.array(idle_im).astype(np.float32)
eyes=[(582,386,646,467),(750,381,791,455)]
for x0,y0,x1,y1 in eyes:
 cx=(x0+x1)/2;cy=(y0+y1)/2
 rx=(x1-x0)/2+7;ry=(y1-y0)/2+7
 # Fill vertically between face pixels above and below the eye.
 for x in range(int(cx-rx-3),int(cx+rx+4)):
  top=a[int(cy-ry-5),x,:3].copy()
  bot=a[int(cy+ry+5),x,:3].copy()
  for y in range(int(cy-ry-3),int(cy+ry+4)):
   dist=((x-cx)/rx)**2+((y-cy)/ry)**2
   t=np.clip((1.15-dist)/.25,0,1)
   u=np.clip((y-(cy-ry-5))/(2*ry+10),0,1)
   col=top*(1-u)+bot*u
   a[y,x,:3]=a[y,x,:3]*(1-t)+col*t
blink_im=Image.fromarray(np.uint8(np.clip(a,0,255)),'RGBA')
layer=Image.new('RGBA',(4096,4096),(0,0,0,0))
d=ImageDraw.Draw(layer)
for x0,y0,x1,y1 in eyes:
 cy=(y0+y1)/2
 d.arc((x0*4,(cy-25)*4,x1*4,(cy+20)*4),start=15,end=165,fill=(92,52,28,255),width=44)
blink_im.alpha_composite(layer.resize((1024,1024),Image.Resampling.LANCZOS))
blink_im.save(RAW+'stage1_chick_blink_raw.png')

# Background masters are archived before deriving 2x backgrounds.
bgcode=open('/workspace/boss_art/batch2_master/work/bg.py').read().split('if __name__')[0]
b=dict(math=math)
exec(bgcode,b)
b['SRC']=RAW+'bg_forest_base_raw.png'

# Recreate original color grading at full native background resolution.
native=Image.open(b['SRC']).convert('RGB')
W0,H0=native.size
sc=W0/410
top=round(44*sc)
# Map the exact same crop as the original.
native2=native.transform((W0,round(502*sc)),Image.Transform.AFFINE,(1,0,0,0,1,44*sc),resample=Image.Resampling.BICUBIC)
ar=np.asarray(native2).astype(np.float32)/255
yy=np.arange(ar.shape[0])[:,None]/sc
xx=np.arange(ar.shape[1])[None,:]/sc
r,g,bl=ar[...,0].copy(),ar[...,1].copy(),ar[...,2].copy()
lum=.299*r+.587*g+.114*bl
ground=np.clip((yy-222)/18,0,1)*np.clip((lum-.28)/.12,0,1)
band=np.clip((yy-290)/20,0,1)*np.clip((470-yy)/30,0,1)
for i,n in enumerate((r*.80,g*.93,bl*.92+.02)):
 ar[...,i]=ar[...,i]*(1-ground)+n*ground
lum2=.299*ar[...,0]+.587*ar[...,1]+.114*ar[...,2]
k=.22*band*ground
ar=ar*(1-k[...,None])+lum2[...,None]*k[...,None]
ar*=(1-.06*ground)[...,None]
nx=(xx-205)/205;ny=(yy-251)/251
vig=np.clip(np.nan_to_num((np.sqrt(nx*nx*.9+ny*ny)-.62)/.55),0,1)**1.6
ar*=(1-.42*vig)[...,None]
graded=Image.fromarray((np.clip(ar,0,1)*255).round().astype(np.uint8))
graded.save(RAW+'bg_forest_base_graded_raw.png')

# Render the procedural sunbeams directly at 1640x2008.
sun_id=bgcode.index('def sunbeams():')
sun_code=bgcode[sun_id:].replace('return downsample(im, (W, H))','return im')
exec(sun_code,b)
sunraw=b['sunbeams']()
sunraw.save(RAW+'bg_forest_sunbeams_raw.png')
manifest['bg_forest_base_graded_raw']={'source':RAW+'bg_forest_base_raw.png','archive_size':list(graded.size),'note':'Original crop and color grading at native source resolution'}
manifest['bg_forest_sunbeams_raw']={'source':'/workspace/boss_art/batch2_master/work/bg.py','archive_size':list(sunraw.size),'note':'Procedural original 1640x2008 rendering'}
manifest['stage1_chick_blink_raw']={'source':RAW+'stage1_chick_idle_raw.png','archive_size':[1024,1024],'note':'Closed eyes derived from native idle pose'}
json.dump(manifest,open(RAW+'stage1_manifest.json','w'),indent=2)

graded.resize((820,1004),Image.Resampling.LANCZOS).save(OUT+'bg_forest_base_2x.png',optimize=True)
b['downsample'](sunraw,(820,1004)).save(OUT+'bg_forest_sunbeams_2x.png',optimize=True)

# ---------- Sprite rendering ----------
SS=4 # internal pixels per original logical pixel; final output is 2x.

def blur(m,r):
 im=Image.fromarray(np.uint8(np.clip(m,0,1)*255),'L').filter(ImageFilter.GaussianBlur(r))
 return np.asarray(im).astype(np.float32)/255

def smooth(u):
 u=np.clip(u,0,1);return u*u*(3-2*u)

def bbox(a,thr=.5):
 ys,xs=np.where(a[:,:,3]>thr)
 return int(xs.min()),int(ys.min()),int(xs.max())+1,int(ys.max())+1

names={
'chick_stage1':'stage1_chick_idle_raw',
'chick_blink':'stage1_chick_blink_raw',
'chick_guard_open':'stage1_chick_guard_open_raw',
'chick_guard':'stage1_chick_guard_raw',
'chick_attack':'stage1_chick_attack_raw',
'chick_hurt':'stage1_chick_hurt_raw',
'beetle_idle':'beetle_idle_raw',
'beetle_windup':'beetle_windup_raw',
'beetle_attack':'beetle_attack_raw',
'beetle_flip':'beetle_stagger_raw',
'beetle_roll0':'beetle_roll_raw',
'beetle_roll1':'beetle_roll_1_raw',
'beetle_roll2':'beetle_roll_2_raw',
'beetle_roll3':'beetle_roll_3_raw',
}
A={k:premul(rgba(Image.open(RAW+v+'.png'))) for k,v in names.items()}
BB={n:bbox(A[n]) for n in A}

def h(n): return BB[n][3]-BB[n][1]
def w(n): return BB[n][2]-BB[n][0]
def shell_w(n):
 p=A[n];al=p[:,:,3]
 u=np.where(al[:,:,None]>1e-4,p[:,:,:3]/np.maximum(al[:,:,None],1e-4),0)*255
 m=(al>200/255)&(u[:,:,2]>u[:,:,0]+8)&(u[:,:,2]>60)
 ys,xs=np.where(m);return xs.max()-xs.min()

class Pose:
 def __init__(s,name,rel):
  s.name=name;s.rel=rel;s.img=A[name]
  x0,y0,x1,y1=BB[name]
  s.cx=(x0+x1)/2;s.bottom=y1;s.w=x1-x0;s.h=y1-y0
  s.channels=[Image.fromarray(np.ascontiguousarray(s.img[:,:,i]),'F') for i in range(4)]

def place(pose,cell,anchor,k,sx=1.,sy=1.,rot=0.,dx=0.,dy=0.,ax=None,ay=None,alpha=1.,tint=None):
 cw,ch=cell
 f=k*pose.rel*SS
 ax=pose.cx if ax is None else ax
 ay=pose.bottom if ay is None else ay
 th=math.radians(rot);c,sn=math.cos(th),math.sin(th)
 ox=(anchor[0]+dx)*SS;oy=(anchor[1]+dy)*SS
 m00=c/(sx*f);m01=sn/(sx*f)
 m10=-sn/(sy*f);m11=c/(sy*f)
 tx=ax-(m00*ox+m01*oy);ty=ay-(m10*ox+m11*oy)
 arr=np.stack([np.asarray(chm.transform((cw*SS,ch*SS),Image.Transform.AFFINE,(m00,m01,tx,m10,m11,ty),resample=Image.Resampling.BICUBIC)) for chm in pose.channels],axis=2)
 arr=np.clip(arr,0,1)
 arr[:,:,:3]=np.minimum(arr[:,:,:3],arr[:,:,3:4])
 return arr*alpha

def new_cell(cw,ch): return np.zeros((ch*SS,cw*SS,4),np.float32)
def over(dst,src):
 a=src[:,:,3:4]
 dst[:,:,:3]=src[:,:,:3]+dst[:,:,:3]*(1-a)
 dst[:,:,3:4]=a+dst[:,:,3:4]*(1-a)

NS=globals()
beetle=open('/workspace/boss_art/stage1_painted_master/beetle_sheets.py').read()
exec(beetle[beetle.index('def horn_mask'):beetle.index('ANCHOR=(120, BASE)')])
# Use the latest single-pose animation sequences.
fixed=open('/workspace/stage1_fix/beetle_fix.py').read()

live={}
mapping={
'stage1_idle_8f':'S1_CHICK_IDLE','stage1_guard_4f':'S1_CHICK_GUARD','stage1_attack_6f':'S1_CHICK_ATTACK','stage1_hurt_4f':'S1_CHICK_HURT',
'beetle_idle_6f':'S1_BEETLE_IDLE','beetle_windup_6f':'S1_BEETLE_WINDUP','beetle_attack_6f':'S1_BEETLE_ATTACK','beetle_hurt_stagger_6f':'S1_BEETLE_HURT','beetle_roll_ball_4f':'S1_BEETLE_ROLL'}
for k,v in mapping.items():
 im=Image.open('/workspace/stage1_hd_work/'+v+'.png').convert('RGBA')
 cw=160 if k.startswith('stage1') else 200
 live[k]=[np.array(im.crop((i*cw,0,(i+1)*cw,160))) for i in range(im.width//cw)]

def shift(a,dx,dy):
 # Integer shift without wrapping.
 out=np.zeros_like(a)
 H,W=a.shape[:2]
 x0=max(0,dx);x1=min(W,W+dx);y0=max(0,dy);y1=min(H,H+dy)
 if x1>x0 and y1>y0: out[y0:y1,x0:x1]=a[y0-dy:y1-dy,x0-dx:x1-dx]
 return out

def finish(cell,body,who,extra_dx=0):
 # Ground the body itself, not translucent effects.
 target=300 if who=='chick' else 302
 margin=16 if who=='chick' else 12
 H,W=cell.shape[:2]
 fac=SS//2
 bm=body[:,:,3]>.5
 ys,xs=np.where(bm)
 # bottom edge in final pixels
 bottom=(ys.max()+1)/fac
 dy=int(round((target+1-bottom)*fac))
 cell=shift(cell,0,dy);body=shift(body,0,dy)

 # Resize premultiplied channels by exact block averaging.
 def reduce(p):
  return p.reshape(H//fac,fac,W//fac,fac,4).mean(axis=(1,3))
 out=reduce(cell);bod=reduce(body)
 alpha=out[:,:,3]
 out[alpha<3/255]=0

 # Correct rounding of the visible baseline.
 for _ in range(3):
  ys,xs=np.where(out[:,:,3]>32/255)
  bottom=int(ys.max())
  if abs(bottom-target)<=1: break
  step=target-bottom
  out=shift(out,0,step)
 
 # Keep effects below the foot line from pushing visual contact downward.
 out[target+1:]=0

 # Remove faint isolated residue; preserve main painted character and connected effects.
 ys,xs=np.where(out[:,:,3]>32/255)
 l,r=int(xs.min()),int(xs.max())
 width=out.shape[1]
 dx=0
 if l<margin: dx=margin-l
 if r+dx>width-1-margin: dx=width-1-margin-r
 if dx: out=shift(out,dx,0)

 # Hard clear outside margins, including near-invisible effect tails.
 out[:,:margin]=0;out[:,width-margin:]=0;out[:margin]=0
 out[out.shape[0]-margin:]=0
 return out

# Chick poses, normalized to the approved idle height.
ci=Pose('chick_stage1',1)
cb=Pose('chick_blink',1)
cg=Pose('chick_guard',h('chick_stage1')/h('chick_guard'))
cgo=Pose('chick_guard_open',h('chick_stage1')/h('chick_guard_open'))
ca=Pose('chick_attack',h('chick_stage1')/h('chick_attack'))
chu=Pose('chick_hurt',h('chick_stage1')/h('chick_hurt'))
K=118/h('chick_stage1')
CA=(78,151)

# Match original chick pose centers approximately.
# The original renderer used the center of each pose's bounding box.

chick=open('/workspace/stage1_fix/chick_fix.py').read()
exec(chick[chick.index('def smear'):chick.index('# idle 8f')])

result={n:[] for n in mapping}
shifts={}

def add_chick(name,pose,sx=1,sy=1,rot=0,dx=0,sm=0):
 body=place(pose,(160,160),CA,K,sx=sx,sy=sy,rot=rot,dx=dx)
 cell=new_cell(160,160)
 if sm:
  smear(cell,CA[0]+dx-40,150-58,sm,length=26)
 over(cell,body)
 result[name].append(finish(cell,body,'chick'))

for i in range(8):
 ph=2*math.pi*i/8;bb=(1-math.cos(ph))/2
 add_chick('stage1_idle_8f',cb if i in (5,6) else ci,sx=1-.008*bb,sy=1+.022*bb)

# Approved v2 sequence: open guard -> both wings raised -> open guard.
for i,(sx,sy) in enumerate([(1,.99),(1.02,.95),(1.025,.93),(1,1.0)]):
 add_chick('stage1_guard_4f',cgo if i in (0,3) else cg,sx=sx,sy=sy)

import ast
def getseq(text,var):
 m=re.search(r'^'+var+r'\s*=\s*\[.*?^\]',text,re.M|re.S)
 s=m.group(0)
 return eval(s.split('=',1)[1],{'dict':dict})

for s in getseq(chick,'aseq'):
 add_chick('stage1_attack_6f',ci if s['src']=='idle' else ca,sx=s['sx'],sy=s['sy'],rot=s['rot'],dx=s['dx'],sm=s['smear'])

for i,s in enumerate(getseq(chick,'hseq')):
 add_chick('stage1_hurt_4f',ci if i==3 else chu,sx=s['sx'],sy=s['sy'],rot=s['rot'],dx=s['dx'])

# Beetles
bi=Pose('beetle_idle',1)
bw=Pose('beetle_windup',shell_w('beetle_idle')/shell_w('beetle_windup'))
ba=Pose('beetle_attack',shell_w('beetle_idle')/shell_w('beetle_attack'))
bf=Pose('beetle_flip',shell_w('beetle_idle')/480)
KX=132/482
BA=(120,151)

def bp(p,s):
 return place(p,(200,160),BA,KX,sx=s.get('sx',1),sy=s.get('sy',1),rot=s.get('rot',0),dx=s.get('dx',s.get('back',0)))

for i in range(6):
 ph=2*math.pi*i/6;bb=(1-math.cos(ph))/2
 body=bp(bi,dict(sy=1+.028*bb,sx=1-.010*bb,rot=.5*math.sin(ph)))
 eye_pulse(body,.15+.85*bb)
 cell=new_cell(200,160);over(cell,body)
 result['beetle_idle_6f'].append(finish(cell,body,'beetle'))

wu=fixed[fixed.index('# ---------------- windup'):fixed.index('# ---------------- attack')]
for s in getseq(wu,'seq'):
 body=bp(bi if s['m']<.5 else bw,s)
 cell=new_cell(200,160)
 glow_horn(cell,body,s['glow'],s['sweep'])
 over(cell,body)
 if s['dust']>=0: dust(cell,BA[0]-52,149,s['dust'],seed=5)
 result['beetle_windup_6f'].append(finish(cell,body,'beetle'))

for s in getseq(fixed,'aseq'):
 body=bp({'wind':bw,'atk':ba,'idle':bi}[s['src']],s)
 cell=new_cell(200,160);over(cell,body)
 if s['slash']>0:
  slash_arc(cell,BA[0]+s['dx']-52,151-62,min(1,s['slash']+.15),min(1,s['slash']))
 if s['dust']>=0: dust(cell,BA[0]+s['dx']+50,149,s['dust'],seed=9,n=7)
 result['beetle_attack_6f'].append(finish(cell,body,'beetle'))

for s in getseq(fixed,'hseq'):
 body=bp(bi if s['kind']=='idle' else bf,s)
 cell=new_cell(200,160);over(cell,body)
 result['beetle_hurt_stagger_6f'].append(finish(cell,body,'beetle'))

for i in range(4):
 n=f'beetle_roll{i}'
 p=Pose(n,1)
 body=place(p,(200,160),(100,151),111/h(n),sx=1 if i%2==0 else .995,sy=1 if i%2==0 else 1.01)
 result['beetle_roll_ball_4f'].append(finish(body.copy(),body,'beetle'))

# Clean white/neutral fringe while preserving warm slash effects.
def clean(out):
 a=np.array(unpremul_img(out))
 al=a[:,:,3]
 rgb=a[:,:,:3].astype(int)
 edge=(al>0)&(al<220)&(rgb.min(2)>175)&((rgb.max(2)-rgb.min(2))<65)
 if edge.any():
  core=(al>=220)&(rgb.mean(2)<175)
  from importlib.machinery import SourceFileLoader
  sys_path='/workspace/boss_cutout'
  import sys
  if sys_path not in sys.path:sys.path.insert(0,sys_path)
  from cutout import propagate_color
  ref,known=propagate_color(a[:,:,:3].astype(np.float32),core,6)
  fix=edge&known
  a[fix,:3]=np.uint8(np.clip(ref[fix],0,255))
  a[edge&~known]=0
 a[a[:,:,3]<=2]=0
 return Image.fromarray(a,'RGBA')

for name,frames in result.items():
 cw=320 if name.startswith('stage1') else 400
 cols=len(frames)//2
 sheet=Image.new('RGBA',(cols*cw,640),(0,0,0,0))
 for i,f in enumerate(frames):
  sheet.paste(clean(f),((i%cols)*cw,(i//cols)*320))
 sheet.save(OUT+name+'_2x.png',optimize=True)
 print(name,sheet.size,flush=True)
