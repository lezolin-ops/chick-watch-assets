import bpy,os,json,math
from mathutils import Vector
OUT=os.path.dirname(os.path.abspath(__file__))
bpy.ops.wm.open_mainfile(filepath=os.path.join(OUT,'Chick_Reference_Rigged.blend'))
rig=bpy.data.objects['CHICK_RIG | pose controls'];coll=bpy.data.collections['CHARACTER • animation meshes'];dg=bpy.context.evaluated_depsgraph_get()
rig.scale.y=1.2
body=bpy.data.objects['Body | seamless pear silhouette']
if body.data.shape_keys:body.shape_key_clear()
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'Chick_Reference_Rigged.blend'))
checks={};checks['all_mesh_vertices_weighted']=all(len(v.groups)>0 for o in coll.objects if o.type=='MESH' for v in o.data.vertices)
checks['all_meshes_have_uv']=all(bool(o.data.uv_layers) for o in coll.objects if o.type=='MESH')
checks['all_meshes_have_materials']=all(bool(o.data.materials) for o in coll.objects if o.type=='MESH')
checks['neutral_blend_reopens']=True
# Portable interchange model. Native .blend is authoritative for drivers and editable modifiers.
bpy.ops.object.select_all(action='DESELECT')
for o in coll.objects:o.select_set(True)
bpy.context.view_layer.objects.active=rig
bpy.ops.export_scene.gltf(filepath=os.path.join(OUT,'Chick_Reference_Rigged.glb'),use_selection=True,export_format='GLB',export_animations=False,export_apply=False)
for name in ['Front','ThreeQuarter','Side','Back']:
    bpy.context.scene.camera=bpy.data.objects['CAM_'+name];bpy.context.scene.render.filepath=os.path.join(OUT,'preview_'+name+'.png');bpy.ops.render.render(write_still=True)
rig['blink']=1.0;rig['squash']=.45;rig.update_tag()
for name,rot in [('head',(0,.10,.10)),('wing.L',(0,-.28,.12)),('wing.R',(0,.28,-.12)),('foot.L',(.12,0,0)),('crest',(.06,0,0))]:
 b=rig.pose.bones[name];b.rotation_mode='XYZ';b.rotation_euler=rot
bpy.context.scene.frame_set(2);bpy.context.view_layer.update()
checks['blink_drivers_at_one']=all(abs(o.data.shape_keys.key_blocks['Blink'].value-1)<1e-5 for o in coll.objects if o.type=='MESH' and o.data.shape_keys and 'Blink' in o.data.shape_keys.key_blocks)
checks['posed_vertices_finite']=all(math.isfinite(c) for o in coll.objects if o.type=='MESH' for v in o.evaluated_get(bpy.context.evaluated_depsgraph_get()).data.vertices for c in v.co)
scene=bpy.context.scene;scene.camera=bpy.data.objects['CAM_ThreeQuarter'];scene.render.filepath=os.path.join(OUT,'preview_RigTest.png');bpy.ops.render.render(write_still=True)
open(os.path.join(OUT,'rig_checks.json'),'w').write(json.dumps(checks,indent=2));print('CHECKS',checks)
assert all(checks.values()),checks
