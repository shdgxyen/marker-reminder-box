"""Check real exported solids. Requires manifold3d + numpy. Does not simulate force or printer error."""
import argparse,json,sys
from pathlib import Path
import numpy as np
import manifold3d as m
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'cad'))
from export import read_stl
M=m.Manifold
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('folder',type=Path)
root=parser.parse_args().folder
p=json.loads((root/'尺寸.json').read_text())
r=p['diameter']/2
cr=p['cap_diameter']/2
L=p['length_pen']; C=p['cap_length']
D=L+33
def read(i):
    t=np.array(list(read_stl(next(root.glob(f'{i:02d}_*.stl')))),dtype=np.float32)
    verts,ids=np.unique(t.reshape(-1,3),axis=0,return_inverse=True)
    s=M(m.Mesh(verts,ids.reshape(-1,3).astype(np.uint32)))
    assert not s.is_empty(),i
    return s
def cyl(x,y,z,diam,h,direction='z'):
    return M.cylinder(h,diam/2,circular_segments=72).rotate(
        {'z':(0,0,0),'y':(-90,0,0),'x':(0,90,0)}[direction]).translate((x,y,z))
def box(x,y,z,a,b,c):
    return M.cube((a,b,c)).translate((x,y,z))
checks=0
def clear(name,a,b,limit=0.001):
    global checks
    v=(a^b).volume()
    assert v<limit, (name,'interference mm3',round(v,5))
    checks+=1

base=read(10).translate((0,0,-36))
for i in (8,9):
    typ='IR' if i==8 else 'SW'
    plate=read(i).translate((0,0,-4))
    pod=read(i-5)
    pilot=read(i-3).translate((0,0,-4))
    # Nominal plug swept through each loose panel before installing the pod.
    # The openings include room for the keyed body and small moulding ribs.
    width=14 if i==8 else 9
    plug=box(-width/2,19,-12,width,9,22)
    for panel,slots in [(pilot,2),(plate,6)]:
        for j in range(slots):
            x=8+(j+.5)*100/3
            clear('precrimped harness through deck',panel,plug.translate((x,28,0)))
            clear('harness route from centre through pod opening',panel,
                box(x-(r+7.5 if i==8 else .8),49,-6,2*r+15 if i==8 else 1.6,6,8))
    clear('base to panel',base,plate)
    clear('strip',plate,box(8,6.5,-1.2,200,10,2))
    for bx in [5.5,210.5]:
        for by in [26,D/2,D-7]:
            clear('deck screws',plate,cyl(bx,by,-4,3,4)+cyl(bx,by,0,5.5,3))
            clear('insert pilot',base,cyl(bx,by,-9,p['insert_bore']-.1,5))
    pen=cyl(0,-3,16+r,2*r,L-C,'y')+cyl(0,L-C-3,16+r,2*cr,C,'y')
    deflection=(pen^pod)
    print(typ, 'barrel overlap mm³',round(deflection.volume(),3))
    if i==8: clear('pen to IR',pod,pen)
    else:
        assert deflection.volume()>0.001
        x0,y0,z0,x1,y1,z1=deflection.bounding_box()
        # The only intentional overlap is the elastic clip.
        assert 31.59<=y0<=y1<=37.01 and z0>=16+r-0.01 and max(abs(x0),abs(x1))<=r+.01
    boards=[box(22,D-61,-32,70,40,24),box(122,D-60,-32,70,50,25)]
    for k in range(6):
        x=8+(k+.5)*100/3
        at=pod.translate((x,28,0))
        clear('seat',plate,at)
        clear('pen and cap',plate,pen.translate((x,28,0)))
        clear('pair of mounts',at,at.translate((100/3,0,0)))
        for dx,y in [(-10.4,11.3),(10.4,45.8)]:
            bolt=cyl(dx,y,-9,3,12)+cyl(dx,y,3,5.5,3)+cyl(dx,y,-4.5,7,.5)+cyl(dx,y,-6.9,6.4,2.4)
            clear('socket fastener',pod,bolt)
            clear('fastener to plate',plate,bolt.translate((x,28,0)))
            clear('fastener to shell',base,bolt.translate((x,28,0)))
            for board in boards:
                clear('fastener to electronics',board,bolt.translate((x,28,0)))
            clear('driver clearance',pod,cyl(dx,y,3,5.4,28))
        if i==8:
            for sign in (-1,1):
                lens=cyl(r+1.36,24,16+r-.7,3.2,4.04,'x')+cyl(r+5.4,24,16+r-.7,4.2,1.15,'x')
                clear('diode pocket',pod,lens.scale((sign,1,1)))
                for y in (22.73,25.27):
                    lead=cyl(sign*(r+7.5),y,-8,1.5,16+r+7)
                    clear('diode lead',pod,lead)
                    clear('diode wire exit',plate,lead.translate((x,28,0)))
            clear('optical axis',pod,cyl(-r-1.5,24,16+r-.7,1.85,2*r+3,'x'))
        else:
            for z in [7.5,9.4,11.2]:
                clear('switch housing',pod,box(-2.9,16.6,z-1.5,5.8,12.8,6.5))
                for yy in [19.75,26.25]:
                    screw=cyl(-6.2,yy,z,2,12,'x')+cyl(-6.2,yy,z,5,.3,'x')+cyl(-8.2,yy,z,3.8,2,'x')+cyl(2.9,yy,z,4.62,1.6,'x')
                    clear('M2 adjusting screw',pod,screw)
            for y in [17.92,23,28.08]:
                terminal=box(-.95,y-1,-7,1.9,2.0,13.0)
                clear('terminal lead',pod,terminal)
                clear('terminal exit',plate,terminal.translate((x,28,0)))
    # Simple 3D envelopes, not exact models of user boards, cables or pins.
    for part in boards:
        clear('electronics to shell',base,part)
        clear('electronics to deck',plate,part)
    clear('between boards',boards[0],boards[1])
print(checks,'rigid intersection checks passed. Determine elastic grip, optics and wiring on a real sample.')
