from PIL import Image,ImageDraw,ImageFont
import numpy as np,json,os

D='/workspace/boss_art/hd_2x_master/'
spec=[
('stage1_idle_8f',320,4),('stage1_guard_4f',320,2),('stage1_attack_6f',320,3),('stage1_hurt_4f',320,2),
('beetle_idle_6f',400,3),('beetle_windup_6f',400,3),('beetle_attack_6f',400,3),('beetle_hurt_stagger_6f',400,3),('beetle_roll_ball_4f',400,2)]
keys=['S1_CHICK_IDLE','S1_CHICK_GUARD','S1_CHICK_ATTACK','S1_CHICK_HURT','S1_BEETLE_IDLE','S1_BEETLE_WINDUP','S1_BEETLE_ATTACK','S1_BEETLE_HURT','S1_BEETLE_ROLL']

def iou(a,b):
 a=a[:,:,3]>32;b=b[:,:,3]>32
 return float((a&b).sum()/max(1,(a|b).sum()))

report={};allframes={};errors=[]
for (n,cw,cols),key in zip(spec,keys):
 im=Image.open(D+n+'_2x.png')
 assert im.mode=='RGBA',(n,im.mode)
 assert im.size==(cw*cols,640),(n,im.size)
 assert im.width<=1280
 old=Image.open('/workspace/stage1_hd_work/'+key+'.png').convert('RGBA')
 chick=n.startswith('stage1');base=300 if chick else 302;margin=16 if chick else 12
 fs=[];stats=[]
 for i in range(cols*2):
  x=(i%cols)*cw;y=(i//cols)*320
  c=np.array(im.crop((x,y,x+cw,y+320)))
  o=np.array(old.crop((i*cw//2,0,(i+1)*cw//2,160)).resize((cw,320),Image.Resampling.NEAREST))
  a=c[:,:,3];rgb=c[:,:,:3].astype(int)
  ys,xs=np.where(a>32)
  l,r,t,b=int(xs.min()),int(cw-1-xs.max()),int(ys.min()),int(ys.max())
  # Strict audit definition: any semitransparent near-white pixel.
  halo=(a>0)&(a<220)&(rgb[:,:,0]>200)&(rgb[:,:,1]>200)&(rgb[:,:,2]>200)
  # Distinguish intentional warm-gold slash cores from neutral white fringe.
  neutral=halo&((rgb.max(2)-rgb.min(2))<65)
  interior=np.asarray(Image.fromarray(np.uint8(a>32)*255).filter(__import__('PIL.ImageFilter',fromlist=['MinFilter']).MinFilter(7)))>0
  ghost=int(((a>32)&(a<210)&interior).sum())
  st=dict(f=i,left=l,right=r,top=t,bottom_margin=int(319-b),baseline=b,area=int((a>32).sum()),white_halo=int(neutral.sum()),bright_edge=int(halo.sum()),translucent_interior=ghost,iou_with_live=round(iou(c,o),3))
  if min(l,r,t,319-b)<margin:errors.append([n,i,'margin',st])
  if abs(b-base)>2:errors.append([n,i,'baseline',st])
  if neutral.any():errors.append([n,i,'white halo',int(neutral.sum())])
  # Any visible pixel at cell borders would indicate bleeding.
  if np.any(a[0]) or np.any(a[-1]) or np.any(a[:,0]) or np.any(a[:,-1]):errors.append([n,i,'cell border'])
  fs.append(c);stats.append(st)
 allframes[n]=fs
 areas=[s['area'] for s in stats]
 report[n]=dict(size=list(im.size),min_margin=min(min(s['left'],s['right'],s['top'],s['bottom_margin']) for s in stats),baseline=[min(s['baseline'] for s in stats),max(s['baseline'] for s in stats)],area_spread_pct=round((max(areas)-min(areas))/max(areas)*100,1),white_halo=sum(s['white_halo'] for s in stats),bright_edge=sum(s['bright_edge'] for s in stats),translucent_interior=sum(s['translucent_interior'] for s in stats),live_iou=[s['iou_with_live'] for s in stats],frames=stats)

cross={}
for who,peaks in {
'chick':[('stage1_idle_8f',0),('stage1_guard_4f',0),('stage1_guard_4f',1),('stage1_guard_4f',2),('stage1_guard_4f',3),('stage1_attack_6f',2),('stage1_hurt_4f',1)],
'beetle':[('beetle_idle_6f',0),('beetle_windup_6f',5),('beetle_attack_6f',2),('beetle_hurt_stagger_6f',2),('beetle_roll_ball_4f',0)]}.items():
 pairs={}
 for i in range(len(peaks)):
  for j in range(i+1,len(peaks)):
   p,q=peaks[i],peaks[j]
   if p[0]==q[0]:continue
   pairs[f'{p[0]}:f{p[1]} / {q[0]}:f{q[1]}']=round(iou(allframes[p[0]][p[1]],allframes[q[0]][q[1]]),3)
 areas=[s['area'] for n,v in report.items() if n.startswith('stage1' if who=='chick' else 'beetle') and 'roll' not in n for s in v['frames']]
 cross[who]=dict(max_iou=max(pairs.values()),ious=pairs,area_spread_pct=round((max(areas)-min(areas))/max(areas)*100,1))
 for k,v in pairs.items():
  if v>.80:errors.append([who,k,'IoU',v])

bgs={}
for n in ['bg_forest_base_2x.png','bg_forest_sunbeams_2x.png']:
 im=Image.open(D+n);bgs[n]=dict(size=list(im.size),mode=im.mode)
 if im.size!=(820,1004):errors.append([n,'size'])

try:font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',18)
except:font=ImageFont.load_default()
# Frames displayed at 75% native 2x, still larger than original 1x.
scale=.75
label=180
board=Image.new('RGBA',(label+int(8*400*scale),9*int(340*scale)+780),(0,0,0,255))
# Use chick width for first rows; beetle cells need 400. Reduce only if combining all.
board=Image.new('RGBA',(160+8*240,9*265+1040),(0,0,0,255))
d=ImageDraw.Draw(board)
for row,(n,cw,cols) in enumerate(spec):
 y=row*265
 d.text((8,y+100),n.replace('stage1_','chick_').replace('_','\n'),fill='white',font=font)
 # PIL doesn't necessarily honor escaped newline consistently; draw separate text below.
 for i,c in enumerate(allframes[n]):
  tw=int(cw*.75);th=240
  x=160+i*(240 if cw==320 else 300)
board=Image.new('RGBA',(2000,9*265+1040),(0,0,0,255))
d=ImageDraw.Draw(board)
for row,(n,cw,cols) in enumerate(spec):
 y=row*265
 lines=n.split('_')
 for j,line in enumerate(lines):d.text((8,y+65+j*24),line,fill=(255,235,170),font=font)
 for i,c in enumerate(allframes[n]):
  tw=int(cw*.75);x=170+i*(230 if cw==320 else 300)
  d.rectangle((x,y,x+tw-1,y+239),fill=(0,0,0) if i%2==0 else (24,38,27))
  cell=Image.fromarray(c).resize((tw,240),Image.Resampling.LANCZOS)
  board.alpha_composite(cell,(x,y))
  by=y+int((300 if cw==320 else 302)*.75)
  d.line((x,by,x+tw-1,by),fill=(130,45,45),width=1)
  st=report[n]['frames'][i]
  d.text((x+3,y+241),f"f{i}  y={st['baseline']}",fill='white',font=font)
y=9*265+15
base=Image.open(D+'bg_forest_base_2x.png').convert('RGBA')
sun=Image.open(D+'bg_forest_sunbeams_2x.png').convert('RGBA')
comp=base.copy();comp.alpha_composite(sun)
board.alpha_composite(base,(10,y));board.alpha_composite(comp,(850,y))
# Native-resolution edge detail on black.
detail=Image.fromarray(allframes['stage1_guard_4f'][1])
board.alpha_composite(detail,(1680,y+100))
detail2=Image.fromarray(allframes['stage1_idle_8f'][5])
board.alpha_composite(detail2,(1680,y+480))
board.convert('RGB').save(D+'stage1_2x_audit.png')

out=dict(sheets=report,cross=cross,backgrounds=bgs,errors=errors)
json.dump(out,open(D+'stage1_2x_audit.json','w'),indent=2)
for n,v in report.items():
 print(n,{k:v[k] for k in v if k!='frames'})
print('cross',json.dumps(cross))
print('errors',errors[:30],len(errors))
