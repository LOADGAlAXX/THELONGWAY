from pathlib import Path

out = Path(__file__).parent
obj = out / "SM_TLW_RoadMarkingsSegment.obj"
mtl = out / "SM_TLW_RoadMarkingsSegment.mtl"

lines = ["# Reusable 50m rural road segment markings", "mtllib SM_TLW_RoadMarkingsSegment.mtl"]
vertices = []
faces = {"faded_yellow": [], "faded_white": []}

def box(material, x0, x1, y0, y1, z0=4.0, z1=6.0):
    base = len(vertices) + 1
    vertices.extend([(x0,y0,z0),(x1,y0,z0),(x1,y1,z0),(x0,y1,z0),
                     (x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)])
    f = faces[material]
    quads = [(1,4,3,2),(5,6,7,8),(1,2,6,5),(2,3,7,6),(3,4,8,7),(4,1,5,8)]
    for q in quads:
        f.append("f " + " ".join(str(base+i-1) for i in q))

# Worn double-yellow center line: short paint flakes and chips leave dark breaks.
for y in (-24.0, 24.0):
    for x0,x1 in [(-2450,-1760),(-1700,-1020),(-950,-300),(-220,430),(500,1110),(1180,1840),(1910,2450)]:
        box("faded_yellow", x0, x1, y-5.0, y+5.0)
    for x0,x1,side in [(-2020,-1930,-1),(-720,-610,1),(390,510,-1),(1550,1650,1)]:
        # Small scuffs, offset to one edge so the stripe does not look geometric.
        box("faded_yellow", x0, x1, y-3.0 if side < 0 else y+1.5,
            y+1.5 if side < 0 else y+5.0)

# Broken, weathered white edge marks: five short dashes on each side per 50m.
for y in (-371.0, 371.0):
    for x0 in (-2350,-1450,-550,350,1250,2150):
        x1 = min(x0 + 420.0, 2480.0)
        box("faded_white", x0, x1, y-5.0, y+5.0)
        # Occasional missing paint chips at either end of the edge dash.
        if int((x0 + 2500) / 900) % 2 == 0:
            pass

with obj.open("w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
    for x,y,z in vertices:
        f.write(f"v {x:.3f} {y:.3f} {z:.3f}\n")
    offset = 0
    for material in ("faded_yellow", "faded_white"):
        f.write(f"usemtl {material}\n")
        for face in faces[material]:
            f.write(face + "\n")

mtl.write_text("""newmtl faded_yellow
Ka 0.26 0.19 0.05
Kd 0.46 0.34 0.09
Ks 0.02 0.02 0.02
Ns 12
newmtl faded_white
Ka 0.34 0.32 0.27
Kd 0.60 0.57 0.49
Ks 0.02 0.02 0.02
Ns 12
""", encoding="utf-8")

print(obj)
