import sys, json
sys.path.insert(0,'/workspace/boss_art/raw_masters')
import archive_stage2_chick_raw as arc
from PIL import Image, ImageDraw, ImageFilter
import numpy as np

RAW=arc.RAW
base=Image.open(RAW+'stage2_chick_idle_raw.png').convert('RGBA')
a=np.array(base).astype(np.float32)
h,w=a.shape[:2]
yy,xx=np.mgrid[:h,:w]
rgb=a[:,:,:3]

def poly(points):
 m=Image.new('L',(w,h),0)
 ImageDraw.Draw(m).polygon(points,fill=255)
 return np.array(m)>0

yellow=(rgb[:,:,0]>220)&(rgb[:,:,1]>180)&(rgb[:,:,2]<175)&(rgb[:,:,0]-rgb[:,:,2]>65)
features=~yellow&(a[:,:,3]>200)
lab=arc.runlen(features,8)
near=np.zeros((h,w),bool);far=np.zeros((h,w),bool)
for target,seeds in [(near,[(606,390),(590,329)]),(far,[(750,390),(763,340)])]:
 for x,y in seeds:
  k=lab[y,x]
  if k==0:
   ys,xs=np.where(lab[y-5:y+6,x-5:x+6]>0)
   k=lab[y-5+ys[0],x-5+xs[0]]
  comp=lab==k
  print('component',x,y,int(comp.sum()))
  target|=comp
holes=arc.runlen(~near,4)
border=set(np.unique(np.r_[holes[0],holes[-1],holes[:,0],holes[:,-1]]).tolist())
near|=~np.isin(holes,list(border))
near=np.array(Image.fromarray(np.uint8(near)*255).filter(ImageFilter.MaxFilter(5)))>0
far=np.array(Image.fromarray(np.uint8(far)*255).filter(ImageFilter.MaxFilter(3)))>0
# Protect the outer contour of the head and the beak.
for y in range(h):
 row=np.where(a[y,:,3]>128)[0]
 if len(row):far[y,max(0,row[-1]-12):]=False
# Far eye only; the lower boundary follows the upper contour of the beak.
beak_x=np.array([720,728,732,736,740,744,748,752,756,760,764,768,775])
beak_y=np.array([409,414,418,422,425,429,432,435,438,442,446,450,455])
boundary=np.interp(xx,beak_x,beak_y)
far=np.zeros((h,w),bool)
far_im=Image.new('L',(w,h),0)
ImageDraw.Draw(far_im).polygon([
(765,337),(760,344),(764,350),(769,358),(773,370),(775,386),(775,400),
(773,412),(770,423),(765,431),(758,437),(750,437),(737,427),(727,417),
(727,402),(728,386),(731,371),(737,359),(745,349),(754,342),(760,337)
],fill=255)
far=(np.array(far_im)>0)&(yy<boundary)
mask=(near|far)&(a[:,:,3]>200)

yyf=np.clip((yy-320)/135,0,1)
fill=np.empty_like(rgb)
fill[:]=np.array([255,215,91],np.float32)
fill[:,:,1]=215-2*yyf
fill[:,:,2]=91-2*yyf

def curve(draw,pts,width):
 pts=[(float(x)*4,float(y)*4) for x,y in pts]
 ink=(78,50,24,255)
 draw.line(pts,fill=ink,width=int(width*4),joint='curve')
 r=width*2
 for x,y in [pts[0],pts[-1]]:
  draw.ellipse((x-r,y-r,x+r,y+r),fill=ink)

# Draw only a crop to save memory.
box=(530,300,790,470)
def make(mode):
 out=a.copy()
 m=mask.copy()
 lid=[]
 if mode=='half':
  # Upper eyelids cover approximately the upper half of each eye.
  near_line=396+8*np.sin(np.pi*np.clip((xx-562)/88,0,1))
  far_line=395+6*np.sin(np.pi*np.clip((xx-732)/41,0,1))
  m &= np.where(near,yy<=near_line,yy<=far_line)
  for x0,x1,y,depth in [(562,650,396,8),(732,772,395,6)]:
   t=np.linspace(0,1,40);lid.append((np.c_[x0+(x1-x0)*t,y+depth*np.sin(np.pi*t)],5.0))
 else:
  for x0,x1,y,depth in [(568,644,394,15),(734,768,391,11)]:
   t=np.linspace(0,1,40);lid.append((np.c_[x0+(x1-x0)*t,y+depth*np.sin(np.pi*t)],5.0))
 alpha=np.array(Image.fromarray(np.uint8(m)*255).filter(ImageFilter.MaxFilter(3))).astype(np.float32)/255
 if mode=='half':
  alpha[np.where(near,yy>near_line,yy>far_line)]=0
 alpha=np.array(Image.fromarray(np.uint8(alpha*255)).filter(ImageFilter.GaussianBlur(.5))).astype(np.float32)/255
 out[:,:,:3]=fill*alpha[:,:,None]+out[:,:,:3]*(1-alpha[:,:,None])
 im=Image.fromarray(np.uint8(np.clip(out,0,255).round()),'RGBA')
 # Restore the short upper beak contour where it meets the far eye.
 t=np.linspace(0,1,50)
 bx=726+(762-726)*t
 by=np.interp(bx,beak_x,beak_y)
 lid.append((np.c_[bx,by],2.8))
 bw,bh=box[2]-box[0],box[3]-box[1]
 layer=Image.new('RGBA',(bw*4,bh*4),(0,0,0,0))
 d=ImageDraw.Draw(layer)
 for pts,width in lid:curve(d,pts-[box[0],box[1]],width)
 im.alpha_composite(layer.resize((bw,bh),Image.Resampling.LANCZOS),dest=(box[0],box[1]))
 return im

if __name__=='__main__':
 arc.manifest.update(json.load(open(RAW+'stage2_chick_manifest.json')))
 ims=[base]
 for mode,key in [('half','blink_half'),('closed','blink')]:
  im=make(mode)
  name='stage2_chick_'+key+'_raw'
  im.save(RAW+name+'.png')
  arc.manifest[name]={'path':RAW+name+'.png','source':RAW+'stage2_chick_idle_raw.png','content_size':[im.getbbox()[2]-im.getbbox()[0],im.getbbox()[3]-im.getbbox()[1]],'archive_size':list(im.size),'resampled':False,'note':f'{mode} eyelid drawing on native high-resolution idle pose; same alignment as idle.'}
  ims.append(im)
 arc.save_json()
 board=Image.new('RGB',(260*3*2,170*2),(20,20,20))
 for i,im in enumerate(ims):
  c=im.crop(box).resize((520,340),Image.Resampling.LANCZOS)
  board.paste(c,(i*520,0),c)
 board.save('/workspace/stage2_hd_work/blinks.png')
 print('blinks saved')
