"""Rebuild the four ground-pivoted wilderness meshes (OBJ, Z up, cm) with Python 3."""
from math import cos, sin, tau, hypot
from pathlib import Path
from random import Random

OUT = Path(__file__).parent
UP = (0, 0, 1)


def add(p, v, s=1):
    return tuple(a + b*s for a, b in zip(p, v))


def cross(a, b):
    x, y, z = a
    u, v, w = b
    return y*w-z*v, z*u-x*w, x*v-y*u


def unit(v):
    length = hypot(*v)
    return tuple(x/length for x in v)


def radial(angle):
    return cos(angle), sin(angle), 0


class Mesh:
    def __init__(self, kind, palette, seed):
        self.name = 'SM_TLW_' + kind
        self.palette = palette
        self.verts = []
        self.faces = []
        self.rand = Random(seed).uniform

    def ring(self, points):
        ids = []
        for p in points:
            ids.append(len(self.verts))
            self.verts.append(p)
        return ids

    def loft(self, rings, mat):
        # Each cross section is counterclockwise as seen from the tip.
        n = len(rings[0])
        for a, b in zip(rings, rings[1:]):
            for i in range(n):
                self.faces.append((mat, a[i-1], a[i], b[i]))
                self.faces.append((mat, a[i-1], b[i], b[i-1]))
        start, end = rings[0], rings[-1]
        for i in range(2, n):
            self.faces.append((mat, start[0], start[i], start[i-1]))
            self.faces.append((mat, end[0], end[i-1], end[i]))

    def limb(self, path, radii, n=6):
        axis = unit(add(path[-1], path[0], -1))
        u = unit(cross(axis, UP if abs(axis[2]) < .9 else (0, 1, 0)))
        v = cross(axis, u)
        rays = [add(add((0,0,0), u, cos(tau*i/n)), v, sin(tau*i/n)) for i in range(n)]
        self.loft([self.ring(add(p, ray, r) for ray in rays) for p,r in zip(path,radii)], 'Bark')

    def write(self):
        lines = ['mtllib '+self.name+'.mtl', 'o '+self.name]
        lines.extend('v %.4f %.4f %.4f' % p for p in self.verts)
        mtl = []
        count = 0
        for mat, rgb in self.palette.items():
            name = self.name + '_' + mat
            mtl.extend(['newmtl '+name, 'Kd %.4f %.4f %.4f' % rgb, 'Ks 0.08 0.08 0.08', 'Ns 3', ''])
            lines.append('usemtl '+name)
            for tag, a, b, c in self.faces:
                if tag != mat:
                    continue
                count += 1
                p, q, r = self.verts[a], self.verts[b], self.verts[c]
                normal = unit(cross(add(q,p,-1), add(r,p,-1)))
                lines.append('vn %.6f %.6f %.6f' % normal)
                # Dominant-axis projection keeps UV tangents valid on steep faces.
                k = max(range(3), key=lambda i: abs(normal[i]))
                for point in (p,q,r):
                    lines.append('vt %.6f %.6f' % (point[(k+1)%3]/200,point[(k+2)%3]/200))
                lines.append('f '+' '.join(f'{idx+1}/{count*3-2+i}/{count}' for i,idx in enumerate((a,b,c))))
        assert count == len(self.faces)
        (OUT/(self.name+'.obj')).write_text('\n'.join(lines)+'\n')
        (OUT/(self.name+'.mtl')).write_text('\n'.join(mtl)+'\n')
        print(self.name, count, 'triangles, bounds', [(round(min(v)),round(max(v))) for v in zip(*self.verts)])


def pine():
    mesh = Mesh('Pine', {'Bark':(.115,.065,.037), 'Needles':(.037,.095,.059),
                         'Growth':(.078,.158,.085)}, 902)
    rand = mesh.rand
    mesh.limb([(0,0,-40),(0,0,42),(3,-5,410),(-8,6,930),(7,0,1390)], [34,21,16,10,2], 10)
    for i in range(12):
        mesh.limb(( (0,0,120+i*13), add((0,0,90+i*14),radial(i*2.4),rand(35,91)) ), (7,2), 5)
    # Drooping whorls of interleaved boughs, scalloped at their outer edges.
    for layer in range(13):
        t = layer/12
        z = 314 + 81*layer
        span = 225 - 179*t
        n = 9-layer//3
        for i in range(n):
            angle = tau*i/n + layer*2.4 + rand(-.13,.13)
            axis, side = radial(angle), radial(angle+tau/4)
            reach = span*rand(.77,1.08)
            base = add((0,0,z+rand(-21,21)),axis,-13)
            rings = []
            for f,w,h,dip in [(0,.18,66,0),(.46,.29,53,-.07),(.81,.21,30,-.24),(1,.024,6,-.29)]:
                center = add(add(base,axis,f*reach),UP,dip*reach)
                rings.append(mesh.ring(add(add(center,side,w*reach*cos(a)),UP,h*sin(a)*rand(.7,1.25))
                                       for a in (tau*j/6 for j in range(6))))
            mesh.loft(rings, 'Growth' if rand(0,1)<.12+.58*t else 'Needles')
    mesh.limb([(0,0,1310),(8,0,1420)], [5,1])
    mesh.loft([mesh.ring(add((6,0,z),radial(i*tau/9),r*rand(.7,1.3)) for i in range(9))
               for z,r in [(1300,52),(1360,29),(1430,2)]], 'Growth')
    mesh.write()


def oak():
    mesh = Mesh('Oak', {'Bark':(.14,.085,.044),'Leaves':(.112,.172,.042),
                        'Growth':(.202,.265,.064)}, 510)
    rand = mesh.rand
    mesh.limb([(0,0,-45),(0,0,42),(-21,6,215),(10,15,350),(18,0,650)], [58,42,33,27,13], 10)
    for i in range(6):
        mesh.limb([(0,0,85),add((0,0,-9),radial(i*2.4),rand(77,115))],[23,11])
    for i in range(10):
        angle = i*2.4
        z = 235+i*34
        root = (-14 if i<3 else 14, 8, z)
        length = 200-1.6*i*i
        elbow = add(add(root, radial(angle),length*.54),UP,129)
        tip = add(add(root,radial(angle),length),UP,rand(204,253))
        mesh.limb([root,elbow,tip], [19,14,7], 7)
        for side in (-1,0,1):
            center = add(tip,radial(angle+side*1.7),rand(47,94))
            center = add(center,UP,rand(-43,50))
            if side:
                mesh.limb([elbow,center],[10,4])
            scale = rand(86,135)
            rings = []
            for dz,r in [(-.78,.41),(-.32,.93),(.31,1),(.81,.52)]:
                rings.append(mesh.ring(add(add(center,UP,scale*(dz+rand(-.12,.12))),
                                           radial(j*tau/8+dz*.4),scale*r*rand(.74,1.23)) for j in range(8)))
            mesh.loft(rings, 'Growth' if rand(0,1)<.18+.055*i else 'Leaves')
    mesh.write()


def stone(kind, size, seed, color):
    mesh = Mesh(kind, {'Granite':color}, seed)
    rand = mesh.rand
    x,y,z = size
    angles = [(i+rand(-.24,.24))*tau/11 for i in range(11)]
    rays = [(x*cos(a)*rand(.83,1.14),y*sin(a)*rand(.84,1.18)) for a in angles]
    rings = []
    for h,s in [(-.25,.78),(.05,1),(.58,.93),(.88,.7),(1,.39)]:
        points = []
        for u,v in rays:
            a = u*s*rand(.88,1.1) + x*.21*h
            b = v*s*rand(.94,1.1) - y*.13*h
            points.append((a,b,z*(h+rand(-.062,.062))-.13*a+.08*b))
        rings.append(mesh.ring(points))
    mesh.loft(rings,'Granite')
    mesh.write()


if __name__ == '__main__':
    pine()
    oak()
    stone('Rock', (44,32,41), 11, (.295,.247,.184))
    stone('Boulder', (180,135,202), 28, (.198,.191,.179))
