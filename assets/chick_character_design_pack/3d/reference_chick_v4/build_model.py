import bpy, math, os, json
from mathutils import Vector
from math import sin, cos, pi
OUT=os.path.dirname(os.path.abspath(__file__))
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.object.select_all(action='SELECT'); bpy.ops.object.delete(use_global=False)
for d in bpy.data.materials: bpy.data.materials.remove(d)
# Reference front is -Y, Z up. Units are character design units.
def mat(name,hex,rough=.65):
    rgb=[int(hex[i:i+2],16)/255 for i in (0,2,4)]
    rgb=[v/12.92 if v<.04045 else ((v+.055)/1.055)**2.4 for v in rgb]
    m=bpy.data.materials.new(name); m.diffuse_color=(*rgb,1); m.use_nodes=True
    p=next(n for n in m.node_tree.nodes if n.type=='BSDF_PRINCIPLED'); p.inputs['Base Color'].default_value=(*rgb,1); p.inputs['Roughness'].default_value=rough
    return m
yellow=mat('01 | Sunflower yellow • reference', 'FFDA4B'); orange=mat('02 | Tangerine beak and feet','FF881F'); blush=mat('03 | Coral cheeks','FF9E7B'); eye=mat('04 | Warm espresso eyes','2C190A',.24); white=mat('05 | Eye sparkle','FFFDF6',.25); lowlight=mat('06 | Soft lower eye fleck','66401B'); browmat=mat('07 | Golden eyebrows','FFB438'); cavity=mat('08 | Warm mouth interior','A43A0C'); tongue=mat('09 | Tongue','F56330'); lower=mat('10 | Lower bill','FBA12B')
char=bpy.data.collections.new('CHARACTER • animation meshes'); bpy.context.scene.collection.children.link(char)
def move(o):
    for c in list(o.users_collection): c.objects.unlink(o)
    char.objects.link(o)
def mesh(name,vs,fs,m,sub=2):
    me=bpy.data.meshes.new(name); me.from_pydata(vs,[],fs); me.update(); o=bpy.data.objects.new(name,me); char.objects.link(o); o.data.materials.append(m)
    for p in me.polygons: p.use_smooth=True
    if sub:
        mod=o.modifiers.new('Silhouette polish • subdivision','SUBSURF'); mod.levels=sub; mod.render_levels=sub
    return o
def uv(o):
    bpy.context.view_layer.objects.active=o; o.active_shape_key_index=0; o.select_set(True); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.smart_project(island_margin=.025); bpy.ops.object.mode_set(mode='OBJECT'); o.select_set(False)
def ell(name,loc,scale,m):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=40,ring_count=24,location=loc); o=bpy.context.object; o.name=name; o.scale=scale; bpy.ops.object.transform_apply(location=False,rotation=False,scale=True); o.data.materials.append(m)
    for p in o.data.polygons:p.use_smooth=True
    move(o); return o
# Smooth pear cross sections; lower belly is wider than upper skull.
profiles=[(.30,.02,.02),(.34,.34,.36),(.43,.72,.62),(.64,1.03,.78),(.84,1.16,.84),(1.06,1.21,.88),(1.28,1.19,.89),(1.40,1.13,.83),(1.48,1.15,.86),(1.57,1.26,.985),(1.70,1.32,1.015),(1.83,1.30,.92),(1.94,1.23,.823),(2.06,1.13,.785),(2.27,1.09,.73),(2.57,.95,.61),(2.82,.72,.47),(3.00,.40,.28),(3.07,.02,.02)]
vs=[]; fs=[]; N=64
for z,rx,ry in profiles:
    for j in range(N):
        a=j*2*pi/N; x=rx*cos(a); y=ry*sin(a)
        # Soft forward cheek volume, fading completely before the central beak.
        if y<0:y-=.065*math.exp(-((abs(x)-.79)/.24)**2-((z-1.86)/.22)**2)
        vs.append((x,y,z))
for k in range(len(profiles)-1):
    for j in range(N): a=k*N+j;b=k*N+(j+1)%N; fs.append((a,b,b+N,a+N))
fs.extend([tuple(reversed(range(N))),tuple((len(profiles)-1)*N+j for j in range(N))]);body=mesh('Body | seamless pear silhouette',vs,fs,yellow,2)
bpy.context.view_layer.update()
def surface(x,z):
    evaluated=body.evaluated_get(bpy.context.evaluated_depsgraph_get())
    hit,pos,normal,index=evaluated.ray_cast(Vector((x,-4,z)),Vector((0,1,0)))
    return pos.y if hit else -.6
# Puffy continuous silhouettes, with front/back quad rings and rounded rims.
def pillow(name,outline,depth,m,center_y=0):
    cx=sum(p[0] for p in outline)/len(outline);cz=sum(p[1] for p in outline)/len(outline); vs=[];fs=[];n=len(outline)
    for f,y in [(.08,-depth),(.45,-depth*.94),(.82,-depth*.65),(1,0),(.82,depth*.65),(.45,depth*.94),(.08,depth)]:
        for x,z in outline: vs.append((cx+(x-cx)*f,center_y+y,cz+(z-cz)*f))
    for k in range(6):
        for j in range(n):a=k*n+j;b=k*n+(j+1)%n;fs.append((a,b,b+n,a+n))
    fs.extend([tuple(reversed(range(n))),tuple(6*n+j for j in range(n))]);return mesh(name,vs,fs,m,2)
crest=pillow('Crest | two flowing rounded feathers',[(-.21,2.96),(-.39,3.10),(-.44,3.21),(-.34,3.29),(-.19,3.28),(-.06,3.22),(-.18,3.39),(-.19,3.53),(-.09,3.58),(.04,3.55),(.17,3.44),(.26,3.28),(.28,3.09),(.22,2.98)],.14,yellow)
for v in crest.data.vertices:v.co.y+=v.co.x*.65
# Visible cheek lobes softened into body, not separate head.
parts=[]; headparts=[crest]
for s,side in [(-1,'R'),(1,'L')]:
    # Rounded wing silhouette with three distinct scallops, smooth volumetric root.
    outline=[(1.02,1.57),(1.20,1.62),(1.36,1.75),(1.49,1.76),(1.57,1.69),(1.57,1.58),(1.48,1.48),(1.59,1.49),(1.62,1.40),(1.58,1.31),(1.45,1.28),(1.51,1.20),(1.48,1.11),(1.39,1.08),(1.25,1.14),(1.14,1.25),(1.04,1.41)]
    wing=pillow('Wing.'+side+' | scalloped fan',[(s*x,z) for x,z in outline],.22,yellow,-.02);
    for v in wing.data.vertices:v.co.y += .95*(abs(v.co.x)-1.04)-.12
    parts.append((wing,'wing.'+side))
    x=s*.55;z=2.14;y=surface(x,z)
    o=ell('Eye.'+side,(x,y-.019,z),(.147,.075,.177),eye);headparts.append(o)
    o.shape_key_add(name='Basis'); key=o.shape_key_add(name='Blink')
    for v in key.data:v.co.z*=.065
    for name,dx,dz,sz,m in [('Sparkle',-.025,.076,.043,white),('Lower fleck',.039,-.072,.022,lowlight)]:
        q=ell(name+'.'+side,(x+dx,y-.087,z+dz),(sz,.012,sz),m);headparts.append(q)
        q.shape_key_add(name='Basis');k=q.shape_key_add(name='Blink')
        for v in k.data:v.co*=.001
    # Surface-conforming blush patch with a shallow thickness, not floating spheres.
    vs=[(s*.79,surface(s*.79,1.88)-.004,1.88)];fs=[]
    for r in range(1,9):
        for j in range(64):
            a=j*2*pi/64;xx=s*.79+.165*cos(a)*r/8;zz=1.88+.127*sin(a)*r/8;vs.append((xx,surface(xx,zz)-.004,zz))
    for j in range(64):fs.append((0,j+1,(j+1)%64+1))
    for r in range(7):
        for j in range(64):
            a=1+r*64+j;b=1+r*64+(j+1)%64;fs.append((a,a+64,b+64,b))
    q=mesh('Cheek.'+side+' | flush coral patch',vs,fs,blush,0);headparts.append(q)
    # Curved warm eyebrow, visibly separate from the eye.
    cu=bpy.data.curves.new('Eyebrow curve','CURVE');cu.dimensions='3D';cu.resolution_u=24;cu.use_fill_caps=True;cu.bevel_depth=.022;cu.bevel_resolution=4;sp=cu.splines.new('BEZIER');sp.bezier_points.add(2)
    for p,(xx,zz) in zip(sp.bezier_points,[(s*.69,2.56),(s*.60,2.61),(s*.52,2.59)]):p.co=(xx,surface(xx,zz)-.025,zz);p.handle_left_type='AUTO';p.handle_right_type='AUTO'
    q=bpy.data.objects.new('Brow.'+side,cu);char.objects.link(q);q.data.materials.append(browmat);headparts.append(q)
    foot=ell('Foot.'+side+' | palm',(s*.55,-.02,.16),(.19,.22,.085),orange);parts.append((foot,'foot.'+side))
    leg=ell('Leg.'+side,(s*.55,.035,.30),(.085,.085,.20),orange);parts.append((leg,'foot.'+side))
    for idx,(dx,dy,ang) in enumerate([(-.15,-.18,-.55),(0,-.25,0),(.15,-.18,.55)]):
        q=ell('Toe.'+side+'.'+str(idx+1),(s*.55+dx,dy,.10),(.088,.20,.065),orange);q.rotation_euler.z=ang;parts.append((q,'foot.'+side))
# A hollow split cone: actual inner surfaces, rim thickness, a recessed throat,
# and a tongue contained within the lower mandible. No flat smile card or U tube.
import bmesh
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
hinge=Vector((0,-.79,2.025))
def fix_normals(o):
    bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(o.data);bm.free()
# Excavate the face beneath the opening, so the yellow body cannot fill the mouth.
bpy.context.view_layer.objects.active=body
for mod in list(body.modifiers):bpy.ops.object.modifier_apply(modifier=mod.name)
normal_source=bmesh.new();normal_source.from_mesh(body.data);normal_tree=BVHTree.FromBMesh(normal_source)
normal_source.normal_update();normal_source.verts.ensure_lookup_table();normal_source.verts.index_update()
normal_kd=KDTree(len(normal_source.verts));source_normals=[]
for vertex in normal_source.verts:normal_kd.insert(vertex.co,vertex.index);source_normals.append(vertex.normal.copy())
normal_kd.balance()
cutter=ell('_mouth_cutter',(0,-.785,2.04),(.221,.265,.115),cavity)
bpy.context.view_layer.objects.active=body
cut=body.modifiers.new('Sculpted mouth recess','BOOLEAN');cut.operation='DIFFERENCE';cut.solver='EXACT';cut.object=cutter
bpy.ops.object.modifier_apply(modifier=cut.name);bpy.data.objects.remove(cutter,do_unlink=True)
for poly in body.data.polygons:poly.use_smooth=True
body.data.update()
# Keep the original smooth skin normals around the Boolean opening.
custom_normals=[]
for v in body.data.vertices:
    nearest=normal_tree.find_nearest(v.co)
    custom_normals.append(source_normals[normal_kd.find(v.co)[1]] if nearest and nearest[3]<.025 else v.normal)
body.data.normals_split_custom_set_from_vertices(custom_normals);normal_source.free()
beak_inner=mat('11 | Burnt orange inner bill','CF5B16',.78)
def cone_half(name,upper=True):
    vs=[];fs=[];segments=48
    # Multiple quad rows establish a rounded conical taper, retaining a fine tip.
    for t,r in [(0,1),(.035,.99),(.16,.92),(.36,.75),(.59,.52),(.81,.28),(.95,.09),(1,.025)]:
        for j in range(segments+1):
            a=(j/segments*pi)+(0 if upper else pi)
            x=.25*r*cos(a)
            y=hinge.y-.28*t
            z=hinge.z+(.135 if upper else .100)*r*sin(a)
            z+=.06*t
            vs.append((x,y,z))
    for i in range(7):
        for j in range(segments):
            a=i*(segments+1)+j;fs.append((a,a+1,a+segments+2,a+segments+1))
    o=mesh(name,vs,fs,orange,0);fix_normals(o);o.data.materials.append(beak_inner)
    subdiv=o.modifiers.new('Rounded cone surface','SUBSURF');subdiv.levels=2;subdiv.render_levels=2
    solid=o.modifiers.new('Real shell wall • 0.018 units','SOLIDIFY');solid.thickness=.018;solid.offset=-1;solid.use_even_offset=True;solid.material_offset=1;solid.material_offset_rim=0
    bevel=o.modifiers.new('Soft rim edge','BEVEL');bevel.width=.004;bevel.segments=3
    return o
upper_beak=cone_half('Beak.Upper | hollow conical shell',True);headparts.append(upper_beak)
lower_beak=cone_half('Beak.Lower | hollow conical shell',False);headparts.append(lower_beak)
# Deep open bowl lining: all depth lies inside the carved body recess.
vs=[];fs=[];N=64
for t,r in [(0,1),(.12,.97),(.4,.84),(.7,.58),(.93,.22),(1,.01)]:
    for j in range(N):
        a=j*2*pi/N;vs.append((.218*r*cos(a),-.807+.215*t,2.04+.111*r*sin(a)))
for k in range(5):
    for j in range(N):a=k*N+j;b=k*N+(j+1)%N;fs.append((a,b,b+N,a+N))
fs.append(tuple(5*N+j for j in range(N)))
liner=mesh('Mouth | recessed throat bowl',vs,fs,cavity,1);fix_normals(liner);headparts.append(liner)
# Tongue starts inside the lower shell and moves with its opening angle.
t=ell('Tongue | inside lower beak',(0,-.915,2.033),(.098,.095,.025),tongue)
bpy.context.view_layer.objects.active=t;bpy.ops.object.select_all(action='DESELECT');t.select_set(True);bpy.ops.object.transform_apply(location=True,rotation=True,scale=True);headparts.append(t);tongue_obj=t
# Follow the rising inner conical floor; a horizontal tongue would pierce its tip.
for vertex in tongue_obj.data.vertices:vertex.co.z+=(-vertex.co.y-.915)*.50+.005
for o in [lower_beak,tongue_obj]:
    o.shape_key_add(name='Basis');key=o.shape_key_add(name='BeakOpen')
    angle=math.radians(42)
    for v in key.data:
        p=v.co-hinge;v.co=hinge+Vector((p.x,p.y*cos(angle)-p.z*sin(angle),p.y*sin(angle)+p.z*cos(angle)))
    key.value=1

# Small yellow rear tail, present in the reference profile.
tail=pillow('Tail | small rear fan',[(-.19,1.04),(-.25,1.22),(-.20,1.44),(-.08,1.48),(0,1.39),(.09,1.46),(.20,1.39),(.22,1.22),(.14,1.08)],.25,yellow,.83);parts.append((tail,'body'))
# Single armature, manually defined predictable weights.
bpy.ops.object.select_all(action='DESELECT');bpy.ops.object.armature_add();rig=bpy.context.object;rig.name='CHICK_RIG | pose controls';move(rig);bpy.ops.object.mode_set(mode='EDIT');eb=rig.data.edit_bones;eb.remove(eb[0])
def bone(name,head,tail,parent=None):
    b=eb.new(name);b.head=head;b.tail=tail
    if parent:b.parent=eb[parent]
    return b
bone('root',(0,0,0),(0,0,.3));bone('body',(0,0,.45),(0,0,1.65),'root');bone('head',(0,0,1.65),(0,0,2.75),'body');bone('crest',(0,0,2.98),(0,0,3.5),'head')
for s,side in [(-1,'R'),(1,'L')]:bone('wing.'+side,(s*1.04,0,1.50),(s*1.48,0,1.35),'body');bone('foot.'+side,(s*.55,0,.30),(s*.55,-.28,.10),'root')
bpy.ops.object.mode_set(mode='OBJECT');rig.show_in_front=True;rig.data.display_type='STICK'
def bind(o,b):
    if o.type!='MESH':
        bpy.context.view_layer.objects.active=o;bpy.ops.object.select_all(action='DESELECT');o.select_set(True);bpy.ops.object.convert(target='MESH');o=bpy.context.object
    vg=o.vertex_groups.new(name=b);vg.add(list(range(len(o.data.vertices))),1,'REPLACE');md=o.modifiers.new('Animation • armature','ARMATURE');md.object=rig;o.parent=rig
    if b=='head':
        bodygroup=o.vertex_groups.new(name='body')
        for v in o.data.vertices:
            z=(o.matrix_world@v.co).z;t=max(0,min(1,(z-1.30)/1.10));t=t*t*(3-2*t)
            vg.add([v.index],t,'REPLACE');bodygroup.add([v.index],1-t,'REPLACE')
    # armature before subdivision
    bpy.context.view_layer.objects.active=o
    while o.modifiers.find(md.name)>0:bpy.ops.object.modifier_move_up(modifier=md.name)
    return o
for o,b in parts:bind(o,b)
for o in headparts:
    bind(o,'crest' if o==crest else 'head')
    if o.name.startswith('Cheek.'):
        wrap=o.modifiers.new('Keep blush on animated skin','SHRINKWRAP');wrap.target=body;wrap.wrap_method='NEAREST_SURFACEPOINT';wrap.offset=.008

vg1=body.vertex_groups.new(name='body');vg2=body.vertex_groups.new(name='head')
for v in body.data.vertices:
    t=max(0,min(1,(v.co.z-1.30)/1.10));t=t*t*(3-2*t);vg1.add([v.index],1-t,'REPLACE');vg2.add([v.index],t,'REPLACE')
md=body.modifiers.new('Animation • armature','ARMATURE');md.object=rig;body.parent=rig;bpy.context.view_layer.objects.active=body
if body.modifiers.find(md.name)>0:bpy.ops.object.modifier_move_up(modifier=md.name)
# Rig sliders drive bilateral blinks; neutral pose stays identical to reference.
rig['blink']=0.0;rig.id_properties_ui('blink').update(min=0,max=1,description='Both eyes close; highlights hide')
for o in char.objects:
    if o.type=='MESH' and o.data.shape_keys and 'Blink' in o.data.shape_keys.key_blocks:
        f=o.data.shape_keys.key_blocks['Blink'].driver_add('value');d=f.driver;d.expression='blink';v=d.variables.new();v.name='blink';v.type='SINGLE_PROP';v.targets[0].id=rig;v.targets[0].data_path='["blink"]'
# Ensure saved/rendered pose uses neutral Basis, never an edit-key preview.
for o in char.objects:
    if o.type=='MESH' and o.data.shape_keys:
        o.active_shape_key_index=0;o.show_only_shape_key=False
        for key in o.data.shape_keys.key_blocks:key.value=1 if key.name=='BeakOpen' else 0
# UV maps for downstream editing.
bpy.ops.object.select_all(action='DESELECT')
for o in list(char.objects):
    if o.type=='MESH' and not o.data.uv_layers:uv(o)
rig['README']='Front = -Y. Pose root/body/head/crest/wing.L/R/foot.L/R. blink slider 0..1. Use the rig squash property. Basic FK rig, no full facial system.'
# Coordinated squash keeps facial attachments and crest with the body.
rig['squash']=0.0;rig.id_properties_ui('squash').update(min=0,max=1)
for axis,expr in [(0,'1+.08*s'),(1,'1+.06*s'),(2,'1-.12*s')]:
    d=rig.pose.bones['body'].driver_add('scale',axis).driver;d.expression=expr;v=d.variables.new();v.name='s';v.type='SINGLE_PROP';v.targets[0].id=rig;v.targets[0].data_path='["squash"]'
rig.scale.y=1.2
rig['beak_open']=1.0;rig.id_properties_ui('beak_open').update(min=0,max=1,description='Hollow conical beak: closed 0, open 1; tongue follows lower bill')
for o in [lower_beak,tongue_obj]:
    d=o.data.shape_keys.key_blocks['BeakOpen'].driver_add('value').driver;d.expression='opening';v=d.variables.new();v.name='opening';v.type='SINGLE_PROP';v.targets[0].id=rig;v.targets[0].data_path='["beak_open"]'
# Reference packed in .blend, optional image editor access.
ref=os.path.join(OUT,'reference.png')
if os.path.exists(ref):bpy.data.images.load(ref).pack()
# Studio presentation collection, separate from exportable character.
studio=bpy.data.collections.new('STUDIO • cameras and lighting');bpy.context.scene.collection.children.link(studio)
def studio_move(o):
    for c in list(o.users_collection):c.objects.unlink(o)
    studio.objects.link(o)
world=bpy.data.worlds.new('Warm ivory studio');bpy.context.scene.world=world;world.use_nodes=True;next(n for n in world.node_tree.nodes if n.type=='BACKGROUND').inputs[0].default_value=(1,1,1,1);next(n for n in world.node_tree.nodes if n.type=='BACKGROUND').inputs[1].default_value=.45
floor=mat('Studio ivory','FFFCF2');p=next(n for n in floor.node_tree.nodes if n.type=='BSDF_PRINCIPLED');p.inputs['Emission Color'].default_value=(1,.97,.9,1);p.inputs['Emission Strength'].default_value=.7;bpy.ops.mesh.primitive_plane_add(size=2000);o=bpy.context.object;o.name='Studio floor';o.data.materials.append(floor);o.location.z=.025;studio_move(o)
def light(name,loc,power,size):
    bpy.ops.object.light_add(type='AREA',location=loc);o=bpy.context.object;o.name=name;o.data.energy=power;o.data.shape='DISK';o.data.size=size;o.rotation_euler=(Vector((0,0,1.6))-o.location).to_track_quat('-Z','Y').to_euler();studio_move(o)
light('Key softbox',(-3,-4,7),230,5);light('Fill softbox',(4,-2,4),140,4);light('Rim softbox',(2,4,6),230,4)
scene=bpy.context.scene;scene.render.engine='CYCLES';scene.cycles.samples=32;scene.cycles.use_denoising=True;scene.render.resolution_x=850;scene.render.resolution_y=1000;scene.render.resolution_percentage=100;scene.view_settings.view_transform='Standard';scene.view_settings.look='None';scene.view_settings.exposure=-.35;scene.render.image_settings.file_format='PNG';scene.render.film_transparent=False
for name,loc in [('Front',(0,-9,2.0)),('ThreeQuarter',(4.8,-8,2.1)),('Side',(9,0,2.0)),('Back',(0,9,2.0))]:
    bpy.ops.object.camera_add(location=loc);cam=bpy.context.object;cam.name='CAM_'+name;cam.rotation_euler=(Vector((0,0,1.8))-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.type='ORTHO';cam.data.ortho_scale=4.05;studio_move(cam)
scene.camera=bpy.data.objects['CAM_Front'];scene.render.fps=24
bpy.ops.object.select_all(action='DESELECT');rig.select_set(True);bpy.context.view_layer.objects.active=rig
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':area.spaces.active.region_3d.view_perspective='CAMERA'
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'Chick_Reference_Rigged.blend'))
report={'blender':bpy.app.version_string,'mesh_objects':sum(o.type=='MESH' for o in char.objects),'base_vertices':sum(len(o.data.vertices) for o in char.objects if o.type=='MESH'),'bones':[b.name for b in rig.data.bones],'reference_packed':os.path.exists(ref)}
open(os.path.join(OUT,'validation.json'),'w').write(json.dumps(report,indent=2))
for name in ['Front','ThreeQuarter','Side']:
    scene.camera=bpy.data.objects['CAM_'+name];scene.render.filepath=os.path.join(OUT,'preview_'+name+'.png');bpy.ops.render.render(write_still=True)
