import bpy,os,json,math,bmesh
from mathutils import Vector
from mathutils.bvhtree import BVHTree
OUT=os.path.dirname(os.path.abspath(__file__))
bpy.ops.wm.open_mainfile(filepath=os.path.join(OUT,'Chick_Reference_Rigged.blend'))
rig=bpy.data.objects['CHICK_RIG | pose controls'];scene=bpy.context.scene
checks={}
coll=bpy.data.collections['CHARACTER • animation meshes']
checks['weighted_meshes']=all(all(v.groups for v in o.data.vertices) for o in coll.objects if o.type=='MESH')
checks['uv_present']=all(o.data.uv_layers for o in coll.objects if o.type=='MESH')
checks['old_flat_beak_removed']=not any('smile rim' in o.name or 'soft upper bill' in o.name or 'smiling cavity' in o.name for o in coll.objects)
# Export evaluated neutral-open meshes, including real shell thickness. Native file
# retains procedural shell modifiers and driven beak morphs for animation.
bpy.ops.object.select_all(action='DESELECT')
for o in coll.objects:o.select_set(True)
bpy.context.view_layer.objects.active=rig
bpy.ops.export_scene.gltf(filepath=os.path.join(OUT,'Chick_Reference_Rigged.glb'),use_selection=True,export_format='GLB',export_apply=True,export_morph=False,export_animations=False)
for name in ['Front','ThreeQuarter','Side']:
    scene.camera=bpy.data.objects['CAM_'+name];scene.render.filepath=os.path.join(OUT,'preview_'+name+'.png');bpy.ops.render.render(write_still=True)
scene.render.resolution_x=720;scene.render.resolution_y=720;scene.cycles.samples=32
for label,loc in [('Front',(0,-7,2.07)),('ThreeQuarter',(3,-6,2.28)),('Side',(6,-.3,2.06))]:
    bpy.ops.object.camera_add(location=loc);cam=bpy.context.object;cam.name='DETAIL_'+label;cam.data.type='ORTHO';cam.data.ortho_scale=.94;cam.rotation_euler=(Vector((0,-1.16,2.015))-cam.location).to_track_quat('-Z','Y').to_euler()
    scene.camera=cam;scene.render.filepath=os.path.join(OUT,'beak_'+label+'.png');bpy.ops.render.render(write_still=True)
def world_bvh(o):
    ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());me=ev.to_mesh()
    tree=BVHTree.FromPolygons([ev.matrix_world@v.co for v in me.vertices],[p.vertices[:] for p in me.polygons]);ev.to_mesh_clear();return tree
for opening in [0,.5,1]:
    rig['beak_open']=opening;rig.update_tag();scene.frame_set(int(opening*10)+1);bpy.context.view_layer.update()
    values=[bpy.data.objects[n].data.shape_keys.key_blocks['BeakOpen'].value for n in ['Beak.Lower | hollow conical shell','Tongue | inside lower beak']]
    checks['opening_'+str(opening)]=all(abs(v-opening)<1e-5 for v in values)
    tongue_tree=world_bvh(bpy.data.objects['Tongue | inside lower beak'])
    for shell in ['Beak.Upper | hollow conical shell','Beak.Lower | hollow conical shell']:
        intersections=tongue_tree.overlap(world_bvh(bpy.data.objects[shell]));checks[shell+'_tongue_clear_'+str(opening)]=not intersections
        print('Tongue triangle intersections',opening,shell,len(intersections))
    scene.camera=bpy.data.objects['DETAIL_ThreeQuarter'];scene.render.filepath=os.path.join(OUT,'beak_open_'+str(opening)+'.png');bpy.ops.render.render(write_still=True)
for name in ['Beak.Upper | hollow conical shell','Beak.Lower | hollow conical shell']:
    o=bpy.data.objects[name];me=o.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh();bm=bmesh.new();bm.from_mesh(me)
    checks[name+'_closed_shell']=all(e.is_manifold for e in bm.edges);bm.free();o.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh_clear()
open(os.path.join(OUT,'rig_checks.json'),'w').write(json.dumps(checks,indent=2));print(checks);assert all(checks.values())
