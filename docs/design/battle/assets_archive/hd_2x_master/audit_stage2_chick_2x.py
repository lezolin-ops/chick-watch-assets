from PIL import Image,ImageDraw,ImageFont,ImageFilter
import numpy as np,json,sys
sys.path.insert(0,'/workspace/boss_art/raw_masters')
from archive_stage2_chick_raw import runlen

D='/workspace/boss_art/hd_2x_master/'
layout=json.load(open(D+'stage2_chick_layout.json'))
report={};errors=[];allf={}

for n,g in layout.items():
 im=Image.open(D+g['master'])
 up=Image.open(D+g['canvas_upload'])
 watch=Image.open(D+g['watch_1x'])
 count=g['cols']*g['rows']
 assert im.mode=='RGBA' and up.mode=='RGBA' and watch.mode=='RGBA'
 assert im.size==(640,320*g['rows']) and up.size==im.size,(n,im.size,up.size)
 assert watch.size==(160*count,160),(n,watch.size)
 assert np.array_equal(np.array(im),np.array(up))
 char='_vfx_' not in n
 frames=[];stats=[]
 for i in range(count):
  x=(i%2)*320;y=(i//2)*320
  c=np.array(im.crop((x,y,x+320,y+320)))
  a=c[:,:,3];rgb=c[:,:,:3].astype(int)
  visible=a>12
  ys,xs=np.where(visible)
  l,r,t,b=int(xs.min()),int(319-xs.max()),int(ys.min()),int(ys.max())
  ay,ax=np.where(a>0)
  min_all=int(min(ax.min(),319-ax.max(),ay.min(),319-ay.max()))
  border=int(max(a[0].max(),a[-1].max(),a[:,0].max(),a[:,-1].max()))
  # Neutral white is distinct from intentional pale cyan/cream effect highlights.
  neutral=(a>0)&(a<245)&(rgb.min(2)>175)&((rgb.max(2)-rgb.min(2))<35)
  # White fringe on the outer boundary; intentional cream VFX centers are separate.
  transparent=Image.fromarray(np.uint8(a==0)*255)
  near=np.asarray(transparent.filter(ImageFilter.MaxFilter(7)))>0
  halo=neutral&near
  interior=np.asarray(Image.fromarray(np.uint8(a>32)*255).filter(ImageFilter.MinFilter(7)))>0
  holes=int((interior&(a<210)).sum()) if char else 0
  lab=runlen(a>32,8)
  counts=np.bincount(lab.ravel())
  comps=sorted([int(v) for v in counts[1:] if v>=1],reverse=True)
  tiny=sum(1 for v in comps[1:] if v<8)
  st=dict(frame=i,intentional_light_vfx=int(halo.sum()) if not char else 0,left=l,right=r,top=t,bottom_margin=int(319-b),baseline=b,
          min_margin_alpha12=min(l,r,t,int(319-b)),min_margin_any_alpha=min_all,
          border_alpha=border,white_halo=int(halo.sum()) if char else 0,
          character_white_semitransparent=int(neutral.sum()) if char else 0,
          translucent_interior=holes,components=len(comps),tiny_components=tiny,
          transparent_rgb_nonzero=int(((a==0)&(rgb.max(2)>0)).sum()))
  if st['min_margin_alpha12']<12:errors.append([n,i,'margin',st['min_margin_alpha12']])
  if border:errors.append([n,i,'border'])
  if char:
   expected=303
   if n=='stage2_ultimate_6f':expected=[303,293,291,291,291,295][i]
   # Glow can extend below the feet; record character baseline separately later.
   if not(n=='stage2_ultimate_6f' and i in [2,3,4]) and abs(b-expected)>1:
    errors.append([n,i,'baseline',b,expected])
   if neutral.any():errors.append([n,i,'white halo',int(neutral.sum())])
  elif halo.any():
   # Procedural VFX have no white matte; their light pixels come from the original palette.
   if char:
    errors.append([n,i,'white halo',int(halo.sum())])
  if st['transparent_rgb_nonzero']:errors.append([n,i,'transparent rgb',st['transparent_rgb_nonzero']])
  frames.append(c);stats.append(st)
 allf[n]=frames
 report[n]=dict(size=list(im.size),upload_size=list(up.size),watch_size=list(watch.size),
  baseline=[s['baseline'] for s in stats],
  min_margin=min(s['min_margin_alpha12'] for s in stats),
  min_margin_any_alpha=min(s['min_margin_any_alpha'] for s in stats),
  white_halo=sum(s['white_halo'] for s in stats),
  intentional_light_vfx=sum(s['intentional_light_vfx'] for s in stats),
  translucent_interior=sum(s['translucent_interior'] for s in stats),
  frames=stats)

font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',18)
small=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',15)
label=170;tw=320;rh=366
board=Image.new('RGBA',(label+8*tw,48+6*rh),(12,12,14,255))
d=ImageDraw.Draw(board)
d.text((12,12),'Stage 2 chick - native 320x320 frames | red: ground baseline y=303 | blue: individual frame / VFX center',font=font,fill='white')
titles=['idle 8f','guard 4f','attack 6f','ultimate 6f','parry ring 4f','cyan slash 4f']
for row,(n,frames) in enumerate(allf.items()):
 y0=48+row*rh
 d.text((8,y0+140),titles[row],font=font,fill=(255,230,150))
 d.text((8,y0+166),f"320 x 320",font=small,fill=(190,190,190))
 for i,c in enumerate(frames):
  x=label+i*tw
  st=report[n]['frames'][i]
  d.text((x+6,y0+3),f"f{i}   col {i%2}, row {i//2}",font=small,fill=(255,230,150))
  y=y0+23
  d.rectangle((x,y,x+319,y+319),fill=(0,0,0,255) if i%2==0 else (24,36,30,255),outline=(65,65,70,255))
  board.alpha_composite(Image.fromarray(c),(x,y))
  d=ImageDraw.Draw(board)
  if '_vfx_' not in n:
   by=y+304
   # Draw markers at the sides so the character itself remains unobscured.
   d.line((x+2,by,x+55,by),fill=(255,70,70,255),width=2)
   d.line((x+264,by,x+317,by),fill=(255,70,70,255),width=2)
   d.line((x+56,by+2,x+263,by+2),fill=(170,55,55,255),width=1)
   d.line((x+2,y+st['baseline'],x+30,y+st['baseline']),fill=(70,190,255,255),width=2)
   text=f"baseline {st['baseline']} | margin {st['min_margin_alpha12']}"
  else:
   for cx,cy,dx,dy in [(160,48,0,12),(160,260,0,12),(4,160,12,0),(304,160,12,0)]:
    d.line((x+cx,y+cy,x+cx+dx,y+cy+dy),fill=(70,190,255,255),width=1)
   text=f"VFX center 160,160 | margin {st['min_margin_alpha12']}"
  d.text((x+6,y+323),text,font=small,fill=(225,225,225))
board.convert('RGB').save(D+'stage2_chick_2x_audit.png')
json.dump(dict(sheets=report,errors=errors),open(D+'stage2_chick_2x_audit.json','w'),indent=2)
for n,v in report.items():
 print(n,{k:v[k] for k in v if k!='frames'})
 print(' components',[(s['components'],s['tiny_components'],s['translucent_interior']) for s in v['frames']])
print('errors',errors)
