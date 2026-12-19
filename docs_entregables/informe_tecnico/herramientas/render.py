"""Render de Calleja con Blender (fondo, sin GUI).
blender -b -P render.py -- <pose.json> <out.png> <modo: real|esquema> [vista: iso|frontal|lateral|planta]
           [--solo link1,link2] [--res 1600] [--muestras 64]
real    : Cycles, materiales realistas, fondo blanco.
esquema : solo líneas blancas (Freestyle) sobre fondo transparente.
"""
import json
import math
import sys

import bpy
from mathutils import Matrix, Vector

argv = sys.argv[sys.argv.index('--') + 1:]
pose, out, modo = argv[0], argv[1], argv[2]
vista = argv[3] if len(argv) > 3 and not argv[3].startswith('--') else 'iso'
opt = {argv[i][2:]: argv[i + 1] for i in range(len(argv)) if argv[i].startswith('--')}
solo = set(opt['solo'].split(',')) if 'solo' in opt else None
res = int(opt.get('res', 1600))

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene

# ------------------------------------------------------------------ materiales (colores por confirmar)
def mat(name, color, rough=0.5, metal=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*color, 1)
    b.inputs['Roughness'].default_value = rough
    b.inputs['Metallic'].default_value = metal
    return m

M = {
    'pla': mat('PLA', (0.95, 0.62, 0.0), 0.5),
    'pa6': mat('PA6GF', (0.78, 0.72, 0.58), 0.75),
    'servo': mat('Servo', (0.015, 0.015, 0.015), 0.35),
    'metal': mat('Metal', (0.85, 0.85, 0.88), 0.15, 1.0),
    'pcb_azul': mat('PCB azul', (0.02, 0.12, 0.45), 0.4),
    'pcb_verde': mat('PCB verde', (0.02, 0.3, 0.1), 0.4),
    'tpu': mat('TPU', (0.85, 0.85, 0.85), 0.9),
}
def material_de(link, mesh):
    m = mesh.lower()
    if 'head' in m or 'cabeza' in m or 'tapa' in m or 'cubierta' in m: return M['pla']
    if 'hip_servo' in m or 'pieza_simetrica.002' in m or 'right_femur_servo.dae' in m: return M['servo']
    if 'caster' in m: return M['metal']
    if 'hc_sr04' in m: return M['pcb_azul']
    if 'camera' in m: return M['pcb_verde']
    if 'foot' in m: return M['tpu']
    return M['pa6']

# ------------------------------------------------------------------ cargar mallas
data = json.load(open(pose))
objs = []
for it in data['items']:
    if solo and it['link'] not in solo:
        continue
    before = set(bpy.data.objects)
    if it['mesh'].lower().endswith('.stl'):
        bpy.ops.wm.stl_import(filepath=it['mesh'])
    else:
        bpy.ops.wm.collada_import(filepath=it['mesh'], import_units=True)
    new = [o for o in bpy.data.objects if o not in before]
    meshes = [o for o in new if o.type == 'MESH']
    T = Matrix(it['matrix']) @ Matrix.Diagonal((*it['scale'], 1))
    for o in meshes:
        o.matrix_world = T @ o.matrix_world
        o.data.materials.clear()
        o.data.materials.append(material_de(it['link'], it['mesh']))
        for p in o.data.polygons:
            p.use_smooth = False
        o['link'] = it['link']
        objs.append(o)
    for o in new:
        if o.type != 'MESH':
            bpy.data.objects.remove(o)

# aristas suaves para el render realista y limpias para Freestyle
for o in objs:
    mod = o.modifiers.new('ang', 'EDGE_SPLIT')
    mod.split_angle = math.radians(30)

# ------------------------------------------------------------------ cámara encuadrada
pts = [o.matrix_world @ Vector(c) for o in objs for c in o.bound_box]
lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
centro, tam = (lo + hi) / 2, (hi - lo).length
dirs = {'iso': Vector((1.0, -1.15, 0.8)), 'frontal': Vector((1, 0, 0.02)), 'lateral': Vector((0, -1, 0.02)),
        'planta': Vector((0.0001, 0, 1)), 'trasera': Vector((-1, -0.6, 0.55)), 'iso2': Vector((1.0, 1.1, 0.7))}
d = dirs[vista].normalized()
cam_data = bpy.data.cameras.new('cam')
cam_data.type = 'ORTHO'
cam = bpy.data.objects.new('cam', cam_data)
sc.collection.objects.link(cam)
cam.location = centro + d * tam * 3
cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
sc.camera = cam
bpy.context.view_layer.update()
# escala ortográfica: proyectar las esquinas sobre el plano de la cámara
R = cam.matrix_world.to_3x3().inverted()
proj = [R @ (p - centro) for p in pts]
w = max(abs(p.x) for p in proj) * 2
h = max(abs(p.y) for p in proj) * 2
asp = w / h if opt.get('aspecto', 'auto') == 'auto' else float(opt['aspecto'])
cam_data.ortho_scale = max(w, h * asp) * float(opt.get('margen', 1.06))
sc.render.resolution_x, sc.render.resolution_y = res, int(res / asp)
cam_data.sensor_fit = 'HORIZONTAL'

# ------------------------------------------------------------------ modo
if modo == 'real':
    sc.render.engine = 'CYCLES'
    sc.cycles.device = 'GPU'
    prefs = bpy.context.preferences.addons['cycles'].preferences
    try:
        prefs.compute_device_type = 'OPTIX'
        prefs.get_devices()
        for dv in prefs.devices:
            dv.use = True
    except Exception:
        sc.cycles.device = 'CPU'
    sc.cycles.samples = int(opt.get('muestras', 96))
    sc.cycles.use_denoising = True
    sc.render.film_transparent = True
    sc.view_settings.view_transform = 'AgX'
    sc.view_settings.look = 'AgX - Medium High Contrast'
    w_ = bpy.data.worlds.new('w'); sc.world = w_; w_.use_nodes = True
    w_.node_tree.nodes['Background'].inputs[0].default_value = (1, 1, 1, 1)
    w_.node_tree.nodes['Background'].inputs[1].default_value = 0.35
    for nombre, loc, en in (('key', (2, -2, 3), 900), ('fill', (-2, -1.5, 1.5), 250), ('rim', (-1.5, 2, 2.5), 500)):
        L = bpy.data.lights.new(nombre, 'AREA'); L.energy = en * tam ** 2 * 0.12; L.size = tam * 1.5
        ob = bpy.data.objects.new(nombre, L); sc.collection.objects.link(ob)
        ob.location = centro + Vector(loc) * tam
        ob.rotation_euler = (centro - ob.location).to_track_quat('-Z', 'Y').to_euler()
    # suelo que solo recoge sombra
    bpy.ops.mesh.primitive_plane_add(size=tam * 20, location=(centro.x, centro.y, lo.z))
    suelo = bpy.context.active_object
    suelo.is_shadow_catcher = True
else:
    sc.render.engine = 'BLENDER_EEVEE_NEXT'
    sc.render.film_transparent = True
    hold = bpy.data.materials.new('hold'); hold.use_nodes = True
    nt = hold.node_tree; nt.nodes.clear()
    o_ = nt.nodes.new('ShaderNodeOutputMaterial'); h_ = nt.nodes.new('ShaderNodeHoldout')
    nt.links.new(h_.outputs[0], o_.inputs[0])
    for o in objs:
        o.data.materials.clear(); o.data.materials.append(hold)
    sc.render.use_freestyle = True
    sc.render.line_thickness_mode = 'ABSOLUTE'
    sc.render.line_thickness = float(opt.get('grosor', 1.6)) * res / 1600
    vl = sc.view_layers[0]
    fs = vl.freestyle_settings
    ls = fs.linesets[0]
    ls.select_by_visibility = True
    ls.visibility = 'VISIBLE'
    ls.select_by_edge_types = True
    ls.select_silhouette = ls.select_border = ls.select_crease = True
    fs.crease_angle = math.radians(float(opt.get('pliegue', 140)))
    st = ls.linestyle = ls.linestyle or bpy.data.linestyles.new('lineas')
    st.color = (1, 1, 1)
    st.thickness = 1.0
    # líneas ocultas finas y discontinuas
    if opt.get('ocultas', '1') == '1':
        ls2 = fs.linesets.new('ocultas')
        ls2.select_by_visibility = True; ls2.visibility = 'HIDDEN'
        ls2.select_by_edge_types = True
        ls2.select_silhouette = ls2.select_border = True; ls2.select_crease = False
        st2 = ls2.linestyle = bpy.data.linestyles.new('ocultas')
        st2.color = (1, 1, 1); st2.alpha = 0.45; st2.thickness = 0.6
        st2.use_dashed_line = True; st2.dash1 = 6; st2.gap1 = 4
    sc.view_settings.view_transform = 'Standard'

sc.render.image_settings.file_format = 'PNG'
sc.render.image_settings.color_mode = 'RGBA'
sc.render.filepath = out
bpy.ops.render.render(write_still=True)

# posiciones 2D de cada link (para las flechas de la portada)
from bpy_extras.object_utils import world_to_camera_view
pos = {}
for o in objs:
    c = sum((o.matrix_world @ Vector(v.co) for v in o.data.vertices), Vector()) / max(1, len(o.data.vertices))
    u = world_to_camera_view(sc, cam, c)
    pos.setdefault(o['link'], []).append((u.x, u.y))
if 'puntos' in opt:
    for nombre, x, y, z in json.load(open(opt['puntos'])):
        u = world_to_camera_view(sc, cam, Vector((x, y, z)))
        pos.setdefault('P:' + nombre, []).append((u.x, u.y))
json.dump({k: [sum(p[0] for p in v) / len(v), sum(p[1] for p in v) / len(v)] for k, v in pos.items()},
          open(out.rsplit('.', 1)[0] + '_anclas.json', 'w'), indent=1)
print('OK', out)
