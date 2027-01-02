import sys,json,os,shutil
sys.path.insert(0,'/workspace/boss_art/raw_masters')
import archive_stage2_chick_raw as arc
from PIL import Image
import numpy as np

P='/cursor/stores/user/grok-bot/agents/090e23ac-020f-448e-b03b-abe9c3b5a8ba/assets/05b3cc4be74dbdb7ec6a4df712390a9c055cce8740f3cbe52cbd9b768e25b1f3.jpg'

if __name__=='__main__':
 arc.manifest.update(json.load(open(arc.RAW+'stage2_chick_manifest.json')))
 old=arc.manifest.pop('stage2_chick_attack_2_raw')
 if old['source']!=P and 'original_copy' in old:
  shutil.copy2(old['original_copy'],arc.RAW+'originals/stage2_chick_attack_2_previous_original.jpg')
 body=arc.cut(Image.open(P))
 arc.archive('attack_2_body',body,P,'Clean high-resolution dash pose without speed trails.')
 body=body.crop(body.getbbox())
 # Native-resolution character with short trails; scale down slightly only to fit trails into 1024 canvas.
 # Keep the archived body untouched and build combined pose on a 1024 canvas.
 # Use same native character pixels and overlap trails behind wings.
 w,h=body.size
 canvas_w,canvas_h=1024,1024
 ox=canvas_w-w-24;oy=(canvas_h-h)//2
 assert ox>=0
 arr=np.zeros((canvas_h,canvas_w,4),np.float32)
 yy,xx=np.mgrid[:canvas_h,:canvas_w].astype(np.float32)
 # Each trail extends backward from behind the head or wing.
 trails=[
  (205,475,.22,13,(91,177,197),175),
  (240,450,.28,9,(218,185,119),165),
  (155,455,.34,15,(91,177,197),195),
  (65,315,.43,14,(91,177,197),190),
  (0,235,.52,12,(218,185,119),175),
  (20,230,.61,13,(91,177,197),185),
  (35,245,.70,12,(91,177,197),180),
  (65,245,.77,9,(218,185,119),170),
 ]
 for start,end,yr,th,col,opacity in trails:
  x0=ox+start-65;x1=ox+end
  x0=max(12,x0)
  cy=oy+h*yr
  t=np.clip((xx-x0)/(x1-x0),0,1)
  half=th*.5*(.15+.85*np.maximum(np.sin(np.pi*np.clip(t,0,1)**.7),0)**.65)
  vertical=np.clip(half+.75-np.abs(yy-cy),0,1)
  horizontal=np.clip(t/.3,0,1)*np.clip((1-t)/.12,0,1)
  al=opacity/255*vertical*horizontal
  al[(xx<x0)|(xx>x1)]=0
  # Composite this trail over existing trail pixels.
  dst=arr[:,:,3]
  out=al+dst*(1-al)
  arr[:,:,:3]=np.where(out[:,:,None]>1e-6,(np.array(col)*al[:,:,None]+arr[:,:,:3]*dst[:,:,None]*(1-al[:,:,None]))/np.maximum(out[:,:,None],1e-6),0)
  arr[:,:,3]=out
 combined=Image.fromarray(np.uint8(np.clip(np.concatenate([arr[:,:,:3]/255,arr[:,:,3:4]],2),0,1)*255+.5),'RGBA')
 combined.alpha_composite(body,(ox,oy))
 a=np.array(combined);a[a[:,:,3]==0]=0
 arc.archive('attack_2',Image.fromarray(a,'RGBA'),P,'Clean high-resolution dash pose with procedurally drawn speed trails behind the character.',extra={'used_by':old.get('used_by',[]),'clean_body':arc.RAW+'stage2_chick_attack_2_body_raw.png'})
 arc.save_json()
 im=Image.open(arc.RAW+'stage2_chick_attack_2_raw.png')
 bg=Image.new('RGBA',im.size,(20,20,20,255));bg.alpha_composite(im)
 bg.convert('RGB').save('/workspace/stage2_hd_work/attack2_fixed.jpg',quality=94)
