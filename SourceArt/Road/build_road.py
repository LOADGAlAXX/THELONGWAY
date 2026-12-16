"""Generate one continuous road from the map's 505-square Unreal R16 heightfield."""
from pathlib import Path
import array, math

base = Path(__file__).parent
heights = array.array('H', (base/'terrain.r16').read_bytes())
def height(x,y):
    i,j = x/800+252, y/800+252
    a,b = int(i), int(j)
    assert 0 <= a < 504 and 0 <= b < 504
    u,v = i-a,j-b
    p = a+b*505
    h = heights[p]*(1-u)*(1-v)+heights[p+1]*u*(1-v)+heights[p+505]*(1-u)*v+heights[p+506]*u*v
    return (h-32768)*100/128

def build():
    offsets = [-560,-470,-400,-376,-366,-200,-29,-19,0,19,29,200,366,376,400,470,560]
    colors = dict(Asphalt='.1 .1 .1', Gravel='.23 .17 .11', Stripe='.72 .52 .12', Edge='.74 .71 .62')
    mesh = base/'SM_TLW_CountryRoad.obj'
    mesh.with_suffix('.mtl').write_text(''.join(f'newmtl {k}\nKd {v}\nKs 0.02 0.02 0.02\n\n' for k,v in colors.items()))
    rows = [tuple(map(float,l.split(','))) for l in (base/'route.csv').read_text().splitlines()]
    with mesh.open('w') as f:
        print('mtllib',mesh.with_suffix('.mtl').name,file=f)
        for i,(x,y) in enumerate(rows):
            for d in offsets:
                lift = {560:-4,470:2}.get(abs(d),4)
                lift = min(lift, (min(i,len(rows)-1-i)-1)*3)
                # UE Interchange flips OBJ Y at import.
                print(f'v {x} {-y-d:.3f} {height(x,y+d)+lift:.3f}\nvt {i/8:.4f} {d/800+.5:.5f}',file=f)
        width = len(offsets)
        for surface in colors:
            print('usemtl',surface,file=f)
            for i in range(len(rows)-1):
                for j,(a,b) in enumerate(zip(offsets,offsets[1:])):
                    d = abs(a+b)/2
                    material = 'Gravel' if d>400 else 'Stripe' if d==24 else 'Edge' if d==371 and i%9<5 else 'Asphalt'
                    if material == surface:
                        p = 1+i*width+j
                        print('f',*(f'{k}/{k}' for k in (p,p+1,p+width+1,p+width)),file=f)
if __name__ == '__main__':
    build()
