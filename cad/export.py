"""Render local, dimension-specific STL files via OpenSCAD. Python >= 3.9, stdlib only."""
from pathlib import Path
import argparse, hashlib, json, re, shutil, struct, subprocess, sys
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from math import isfinite

HERE = Path(__file__).resolve().parent
SCAD = HERE / 'MarkerBox.scad'
PARTS = [
    ('01_孔径试片', 'fit_test', 'ir', 2),
    ('02_卡扣试片_三档', 'clip_test', 'switch', 2),
    ('03_红外座', 'ir', 'ir', 2),
    ('04_微动座', 'switch', 'switch', 2),
    ('05_两槽红外试板', 'deck', 'ir', 2),
    ('06_两槽微动试板', 'deck', 'switch', 2),
    ('07_两槽试板垫架', 'bench_stand', 'ir', 2),
    ('08_六槽红外面板', 'deck', 'ir', 6),
    ('09_六槽微动面板', 'deck', 'switch', 6),
    ('10_六槽通用底盒', 'base', 'ir', 6),
]
def read_stl(path):
    raw = path.read_bytes()
    n = struct.unpack_from('<I',raw,80)[0]
    if 84+n*50 == len(raw):
        for j in range(n):
            yield tuple(struct.unpack_from('<fff',raw,96+50*j+12*k) for k in range(3))
    else:
        it = iter(tuple(map(float,line.split()[1:])) for line in raw.decode().splitlines()
                  if line.lstrip().startswith('vertex '))
        for a in it:
            yield (a,next(it),next(it))

def verify(path, count):
    # A printable closed shell uses each edge once in each direction.
    directions=Counter()
    mesh=defaultdict(set)
    volume6=0
    for tri in read_stl(path):
        if len(set(tri))!=3 or any(not isfinite(x) for pt in tri for x in pt):
            raise ValueError(f'{path.name}: collapsed or invalid triangle')
        for a,b in zip(tri,tri[1:]+tri[:1]):
            directions[(a,b)]+=1
            mesh[a].add(b);mesh[b].add(a)
        (a,b,c),(d,e,f),(g,h,i)=tri
        volume6+=a*(e*i-f*h)+b*(f*g-d*i)+c*(d*h-e*g)
    if not mesh or volume6<=0 or any(k!=1 or directions[(b,a)]!=1 for (a,b),k in directions.items()):
        raise ValueError(f'{path.name}: non-manifold or flipped triangles')
    unseen=set(mesh); groups=0
    while unseen:
        groups+=1; todo=[unseen.pop()]
        while todo:
            new=mesh[todo.pop()]&unseen
            unseen-=new;todo.extend(new)
    if groups!=count:
        raise ValueError(f'{path.name}: expected {count} components, got {groups}')
    dims=[round(max(col)-min(col),2) for col in zip(*mesh)]
    if abs(min(x[2] for x in mesh))>0.001:
        raise ValueError(f'{path.name}: not on bed')
    return dims, round(volume6/6000,2), groups

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--length',type=float,default=145)
    ap.add_argument('--diameter',type=float,default=12)
    ap.add_argument('--cap',type=float,default=15)
    ap.add_argument('--cap-length',type=float,default=38)
    ap.add_argument('--preload',type=float,default=.18)
    ap.add_argument('--bore',type=float,default=3.6)
    ap.add_argument('--insert',type=float,default=3.8)
    ap.add_argument('--only',choices=['all','pilot','box'],default='all')
    ap.add_argument('--out',type=Path)
    ap.add_argument('--openscad',type=Path)
    args=ap.parse_args()
    exe=args.openscad or shutil.which('openscad')
    if not exe and sys.platform=='darwin':
        exe=next(Path('/Applications').glob('OpenSCAD*.app/Contents/MacOS/OpenSCAD'),None)
    if not exe:ap.error('Install OpenSCAD or use --openscad path')
    params=dict(length_pen=args.length,diameter=args.diameter,cap_diameter=args.cap,
        cap_length=args.cap_length,clip_preload=args.preload,optic_bore=args.bore,insert_bore=args.insert)
    if not all(isfinite(x) for x in params.values()):ap.error('Dimensions must be finite')
    if not 3.5<=args.insert<=4.0:ap.error('Check the actual insert size')
    code='_'.join(f'{x:g}' for x in params.values())
    out=args.out or HERE/'print'/code
    out.mkdir(parents=True,exist_ok=True)
    stamp=out/'尺寸.json'
    if stamp.exists() and json.loads(stamp.read_text())!=params:ap.error('Select a new --out for different dimensions')
    stamp.write_text(json.dumps(params,indent=2)+'\n')
    def render(item):
        label,part,kind,n=item
        temp=out/(label+'.tmp.stl')
        target=out/(label+'.stl')
        cmd=[str(exe),'--export-format','binstl','-o',str(temp)]
        for k,v in dict(params,part=part,kind=kind,slots=n).items():
            cmd+=['-D',f'{k}={json.dumps(v)}']
        result=subprocess.run(cmd+[str(SCAD)],capture_output=True,text=True)
        if result.returncode or re.search(r'ERROR:|WARNING:|Simple:\s+no',result.stderr) or not temp.exists():
            raise RuntimeError(label+'\n'+result.stderr)
        dims,vol,num=verify(temp,2 if part=='fit_test' else 1)
        temp.replace(target)
        info=f'{label}   {" × ".join(map(str,dims))} mm   实体 {num}   实心体积 {vol} cm³'
        print(info,flush=True)
        return info+'   SHA256 '+hashlib.sha256(target.read_bytes()).hexdigest()
    chosen=PARTS if args.only=='all' else PARTS[:7] if args.only=='pilot' else PARTS[2:4]+PARTS[7:]
    with ThreadPoolExecutor(max_workers=2) as pool: report=list(pool.map(render,chosen))
    (out/('网格检查_'+args.only+'.txt')).write_text('\n'.join(report)+'\n')
    print(out)
if __name__=='__main__':main()
