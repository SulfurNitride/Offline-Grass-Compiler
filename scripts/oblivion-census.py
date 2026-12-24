#!/usr/bin/env python3
"""Sums up census.csv: which objects Oblivion drew, and which models it sent again.

    python3 scripts/oblivion-census.py OUT

The file comes from the step "census FRAMES" of the test plugin (oblivion/oracle/src/Census.h).
"""
import csv,sys,re,collections as C
rows=[r for r in csv.DictReader(open(sys.argv[1]+'/census.csv'),restkey='x')]
D=[r for r in rows if r['kind']=='draw']; K=[r for r in rows if r['kind']=='pack']
def f(x): return float(x or 0)
def kind(p):
    if 'FaceGen' in p or 'Bip01' in p or '-> ' in p: return 'person/creature'
    for k,v in (('Tree','tree'),('SpeedTree','tree'),('LODLand','LOD land'),('Water','water'),('BASE','object'),('Land','land'),('LOD','LOD'),('Sky','sky')):
        if k in p: return v
    return 'other'
def who(p):
    m=re.search(r'<?([^<]*\([0-9A-F]{8}\) ?-> [^<]*)',p) 
    if m: return m[1]
    m=re.search(r'BASE ([^<]*)',p); return m[1] if m else '?'.join(p.split('<')[:3])
print('total draws %.0f, us %.0f; objects %d'%(sum(f(r['draws']) for r in D),sum(f(r['us']) for r in D),len({r['path'] for r in D})))
def table(t,key,n=14):
    a=C.defaultdict(lambda:[0,0])
    for r in D: a[key(r)][0]+=f(r['draws']); a[key(r)][1]+=f(r['us'])
    print('--',t); [print(f'{v[0]:8.1f} draws {v[1]:8.0f} us  {str(k)[:110]}') for k,v in sorted(a.items(),key=lambda x:-x[1][1])[:n]]
table('kind',lambda r:kind(r['path'])); table('target width',lambda r:r['target']); table('pass',lambda r:r['pass'],16)
table('kind, target',lambda r:(kind(r['path']),r['target']),12)
table('who',lambda r:who(r['path']),25)
print('-- packs: %.0f a frame, %.0f us, of which changed %.1f'%(sum(f(r['draws']) for r in K),sum(f(r['us']) for r in K),sum(f(r['changed']) for r in K)))
a=C.defaultdict(lambda:[0,0,0,0])
for r in K:
    e=a[r['flags']]; e[0]+=f(r['draws']);e[1]+=f(r['us']);e[2]+=f(r['changed']);e[3]+=1
for k,e in a.items(): print('  flags',k,'models %d packs %.1f us %.0f changed %.1f'%(e[3],e[0],e[1],e[2]))
for r in sorted(K,key=lambda r:-f(r['us']))[:22]: print(f"{f(r['draws']):6.2f} packs {f(r['us']):6.1f} us {r['corners']:>6} corners {r['flags']} changed {r['changed']}  {r['path'].split('<')[0]} | {who(r['path'])}"[:170])
