"""Turns an OpenStreetMap download into a level layout.   python -I city.py london in.json out.inl [preview.png]
Works on a fine grid of half-metre pixels. Map data (c) OpenStreetMap contributors, ODbL: openstreetmap.org/copyright"""
import site,sys; sys.path.append(site.getusersitepackages())
import json,math
import numpy as np
from PIL import Image,ImageDraw

def warp_london(x,y):
    k=.62
    if abs(y)<=135: return x*k,y*54/135
    return (x*k,54+(y-135)*k) if y>0 else (x*k,-54-26-(-y-135)*k)   # the quay is wider than the real one: the last stand needs room
C={
 'london':dict(at=(51.50552,-.07536),rot=22.97,warp=warp_london,bound=(-235,-285,235,310),cap=9000,pond=900,low=2,top=6,storey=5.2,
   skip={'Tower Bridge North Tower','Tower Bridge South Tower','HMS Belfast','Tower Bridge'},
   clear=[(-9,-95,9,-50),(2,-88,132,-50),(-8,50,9,340),(-20,54,20,92)],banks=54),
 'capitol':dict(at=(38.88985,-77.00905),rot=0,warp=lambda x,y:(x*.55,y*.55),bound=(-262,-262,262,262),cap=9000,low=2,top=4,storey=7,
   skip={'United States Capitol'},clear=[(-26,-72,92,72)]),
 'midtown':dict(at=(40.7536,-73.9832),rot=29,warp=lambda x,y:(x*.55,y*.55),bound=(-250,-262,290,262),cap=12000,low=2,top=14,storey=22,cell=6.4,merge=1500,
   skip={'Metro-North Railroad Park Avenue Tunnel'},clear=[(-68,-46,20,46)]),
 # far: how far out the harbour is drawn, in metres of the game
 'sydney':dict(at=(-33.8580,151.2150),rot=0,warp=lambda x,y:(x*.55,y*.55),bound=(-290,-290,290,290),cap=7500,low=2,top=13,storey=8,cell=5.2,merge=1000,
   skip={'Sydney Opera House'},clear=[(-45,-130,75,34)],far=640),
 'seattle':dict(at=(47.6205,-122.3493),rot=0,warp=lambda x,y:(x*.55,y*.55),bound=(-280,-280,280,280),cap=7500,low=2,top=9,storey=8,cell=5.2,merge=1000,
   skip={'Space Needle','Space Needle Pavilion'},clear=[(-24,-24,24,24),(-120,-40,-24,40)]),
}
name,src,out=sys.argv[1:4]; c=C[name]; x0,y0,x1,y1=c['bound']; Q=2
els=json.load(open(src,encoding='utf-8'))['elements']
la,lo=c['at']; r=math.radians(c['rot']); cs,sn=math.cos(r),math.sin(r)
def pt(g):
    x=(g['lon']-lo)*111320*math.cos(math.radians(la)); y=-(g['lat']-la)*110574
    return c['warp'](x*cs+y*sn,-x*sn+y*cs)
PAD=60; CELL=c.get('cell',4); W,H=int((x1-x0+2*PAD)*Q),int((y1-y0+2*PAD)*Q)
px=lambda p:((p[0]-x0+PAD)*Q,(p[1]-y0+PAD)*Q)
def new(mode='1'): i=Image.new(mode,(W,H)); return i,ImageDraw.Draw(i)
def area(p): return abs(sum(a[0]*b[1]-b[0]*a[1] for a,b in zip(p,p[1:]+p[:1])))/2
def rings(e):
    if e['type']=='way': g=[pt(g) for g in e.get('geometry',[])]; return ([g[:-1]] if len(g)>3 and g[0]==g[-1] else []),[]
    def join(role):
        seg=[[pt(g) for g in m['geometry']] for m in e.get('members',[]) if m.get('role')==role and m.get('geometry')]; R=[]
        while seg:
            a=seg.pop(); go=True
            while a[0]!=a[-1] and go:
                go=False
                for i,b in enumerate(seg):
                    if a[-1] in(b[0],b[-1]): a+=(b if b[0]==a[-1] else b[::-1])[1:]; seg.pop(i); go=True; break
            if a[0]==a[-1] and len(a)>3: R.append(a[:-1])
        return R
    return join('outer'),join('inner')
def thin(p,tol):
    if len(p)<3: return p
    a,b=np.array(p[0]),np.array(p[-1]); L=np.linalg.norm(b-a)
    q=np.array(p); d=np.linalg.norm(q-a,axis=1) if L<1e-6 else np.abs((b-a)[0]*(q[:,1]-a[1])-(b-a)[1]*(q[:,0]-a[0]))/L
    i=int(d.argmax()); return [p[0],p[-1]] if d[i]<tol else thin(p[:i+1],tol)[:-1]+thin(p[i:],tol)
length=lambda p:sum(math.dist(a,b) for a,b in zip(p,p[1:]))
# --- roads, widest first: a road that runs along one already laid is the other half of it and is dropped
WIDE={'motorway':12,'trunk':11,'primary':10,'secondary':9.5,'tertiary':8.5,'residential':7,'unclassified':7,'pedestrian':5.5}
pieces={}
for e in els:
    t=e.get('tags',{}); h=t.get('highway','').replace('_link','')
    if h in WIDE and t.get('tunnel') not in('yes','building_passage') and t.get('area')!='yes' and not t.get('layer','0').startswith('-'): pieces.setdefault(WIDE[h],[]).append([pt(g) for g in e['geometry']])
sea=None; shore=[]
if 'far' in c:
    import cv2
    F=c['far']; n=2*F+1; sea=np.zeros((n,n),np.uint8)           # one pixel a metre
    R=[rings(e) for e in els if e['type']=='relation' and e.get('tags',{}).get('water')=='harbour']
    for k in (0,1):
        for o in R:
            for p in o[k]: cv2.fillPoly(sea,[np.int32([[round(a+F),round(b+F)] for a,b in p])],1-k)
    print('sea covers %.0f%%'%(100*sea.mean()))
    for g in cv2.findContours(sea,cv2.RETR_EXTERNAL,cv2.CHAIN_APPROX_NONE)[0]:
        if cv2.contourArea(g)>2000: shore.append([(float(a[0][0]-F),float(a[0][1]-F)) for a in cv2.approxPolyDP(g,2.2,True)])
wet=lambda p:sea is not None and abs(p[0])<c['far'] and abs(p[1])<c['far'] and sea[int(p[1]+c['far']),int(p[0]+c['far'])]>0
laid,dl=new(); roads=[]
for w in sorted(pieces,reverse=True):
    seg=pieces[w]; seg.sort(key=length); long=[]
    while seg:
        a=seg.pop(); go=True
        while go:
            go=False
            for i,b in enumerate(seg):
                if b[0]==a[-1]: a=a+b[1:]
                elif b[-1]==a[-1]: a=a+b[::-1][1:]
                elif b[-1]==a[0]: a=b+a[1:]
                elif b[0]==a[0]: a=b[::-1]+a[1:]
                else: continue
                seg.pop(i); go=True; break
        long.append(a)
    for l in sorted(long,key=length,reverse=True):
        fine=[]                         # walk it in steps, keeping the stretches on fresh ground
        for a,b in zip(l,l[1:]):
            n=max(1,int(math.dist(a,b)/1.5)); fine+=[(a[0]+(b[0]-a[0])*k/n,a[1]+(b[1]-a[1])*k/n) for k in range(n)]
        fine.append(l[-1]); runs=[[]]; prev=None
        for p in fine:
            q=px(p); ok=not wet(p) and abs(p[1])>c.get('banks',-4)+4 and x0-20<p[0]<x1+20 and y0-20<p[1]<y1+20 and not laid.getpixel((int(q[0]),int(q[1])))
            if ok:
                if not runs[-1] and prev: runs[-1].append(prev)
                runs[-1].append(p)
            elif runs[-1]: runs[-1].append(p); runs.append([])
            prev=p
        new_=[thin(q,1.4) for q in runs if len(q)>1 and length(q)>14]
        for q in new_: roads.append((w,q)); dl.line([px(p) for p in q],fill=1,width=int(w*1.5*Q),joint='curve')
keepout,dk=new()
for w,q in roads:
    dk.line([px(p) for p in q],fill=1,width=int((w+3.4)*Q),joint='curve')
for b in c['clear']: dk.rectangle([px(b[:2]),px(b[2:])],fill=1)
# --- docks and ponds
water=[]
for e in els:
    t=e.get('tags',{}); n=t.get('name','').lower()
    if t.get('natural')!='water' or not('dock' in n or 'basin' in n or 'pool' in n or t.get('water') in('dock','basin','harbour','lock','pond','reservoir')): continue
    for p in rings(e)[0]:
        if area(p)>c.get('pond',260) and any(x0<a<x1 and y0<b<y1 for a,b in p) and abs(np.mean([b for a,b in p]))>c.get('banks',-1):
            h=len(p)//2; water.append(thin(p[:h+1],2)[:-1]+thin(p[h:]+p[:1],2)[:-1]); dk.polygon([px(a) for a in p],fill=1,outline=1,width=2*Q)
block=np.array(keepout)
if sea is not None:
    water=shore; gy,gx=np.mgrid[0:H,0:W]; F=c['far']; block=block|(sea[np.clip((gy/Q+y0-PAD+F).astype(int),0,2*F),np.clip((gx/Q+x0-PAD+F).astype(int),0,2*F)]>0)
if 'banks' in c: block[int((-c['banks']-y0+PAD)*Q):int((c['banks']-y0+PAD+1)*Q)]=True
# --- buildings. Terraces become one building each.
B=[]
for e in els:
    t=e.get('tags',{}); k=t.get('building')
    if not k or k in('roof','houseboat','ship','bridge','air_shaft') or t.get('name') in c['skip'] or t.get('layer','0').startswith('-'): continue
    o,i=rings(e)
    try: fl=float(t['height'].split()[0])/3.3
    except Exception:
        try: fl=float(t['building:levels'])
        except Exception: fl=0
    kind=2 if k in('castle','church','chapel','barracks') else 1 if k in('office','hotel','commercial','train_station') or fl>8 else 0
    for p in o:
        if area(p)>10 and any(x0<a<x1 and y0<b<y1 for a,b in p): B.append([p,i,fl,kind,t.get('name',''),area(p)])
B.sort(key=lambda b:-b[5]); lab,dL=new('I')
for n,b in enumerate(B):
    dL.polygon([px(a) for a in b[0]],fill=n+1)
    for h in b[1]: dL.polygon([px(a) for a in h],fill=0)
L=np.array(lab); L[block]=0
up=list(range(len(B)+1)); size=[0]+[b[5] for b in B]
def top(a):
    while up[a]!=a: a=up[a]
    return a
for d in(1,2,3):
    for A,Z in((L[:,:-d],L[:,d:]),(L[:-d],L[d:])):
        m=(A!=Z)&(A>0)&(Z>0); pr,ct=np.unique(np.stack([A[m],Z[m]]),axis=1,return_counts=True)
        for (a,b),n in sorted(zip(pr.T.tolist(),ct),key=lambda v:-v[1]):
            if n<5*Q: continue
            a,b=top(a),top(b); fa,fb=B[a-1][2],B[b-1][2]
            if a==b or size[a]+size[b]>c.get('merge',620) or min(size[a],size[b])>c.get('merge',620)*.37 or B[a-1][3]!=B[b-1][3] or(fa and fb and abs(fa-fb)>2): continue
            if size[a]<size[b]: a,b=b,a
            up[b]=a; size[a]+=size[b]; B[a-1][2]=max(fa,fb)
T=np.array([top(a) for a in range(len(B)+1)]); L=T[L]
rng=np.random.default_rng(7); res=[]; b_k=lambda I:B[I[0]-1][3]
ys,xs=np.nonzero(L); ids=L[ys,xs]; order=np.argsort(ids,kind='stable'); ys,xs,ids=ys[order],xs[order],ids[order]
cut=np.flatnonzero(np.diff(ids))+1
for Y,X,I in zip(np.split(ys,cut),np.split(xs,cut),np.split(ids,cut)):
    if len(Y)<38*Q*Q: continue
    P=np.stack([X/Q+x0-PAD,Y/Q+y0-PAD],1); best=None
    for a in range(-45,45,3):           # the turn that fits it in the smallest box
        q=math.radians(a); U=P@np.array([[math.cos(q),-math.sin(q)],[math.sin(q),math.cos(q)]]); s=np.ptp(U,axis=0)
        if best is None or s[0]*s[1]<best[0]*.985: best=(s[0]*s[1],a,U)
    _,yaw,U=best; lo_,hi=U.min(0),U.max(0); n=np.maximum(1,np.round((hi-lo_)/CELL)).astype(int); mid=(lo_+hi)/2
    c0=np.floor((U-mid)/CELL+n/2).astype(int); g=np.zeros(n,int); ok=((c0>=0)&(c0<n)).all(1); np.add.at(g,tuple(c0[ok].T),1); m=g>CELL*CELL*Q*Q*.5
    if m.sum()<3: continue
    full=np.pad(m,2); yard=np.ones_like(m)
    for dx in range(-2,3):
        for dy in range(-2,3): yard&=full[2+dx:2+dx+n[0],2+dy:2+dy+n[1]]
    if yard.sum()>1 and b_k(I)!=2: m=m&~yard          # a courtyard in the middle of anything deep
    q=math.radians(yaw); x=mid[0]*math.cos(q)-mid[1]*math.sin(q); y=mid[0]*math.sin(q)+mid[1]*math.cos(q); b=B[I[0]-1]
    if not(x0<x<x1 and y0<y<y1): continue
    f=b[2] or rng.choice([3,4,4,5]); h=int(np.clip(round(f*3.3/c['storey']+.6),c['low'],c['top']))
    if b[4]=='White Tower': b[3],h=3,5
    if b[4].startswith(('Stephen A. Schwarzman','Grand Central Terminal')): b[3]=2
    res.append(dict(x=x,y=y,yaw=yaw,m=m,h=h,k=b[3],n=b[4],far=math.hypot(x,y)))
res.sort(key=lambda b:b['far']); tot=0; keep=[]
for b in res:
    v=int(b['m'].sum())
    if tot>c['cap']*.6: b['h']=min(b['h'],3)
    if tot+v*b['h']>c['cap']: b['h']=2
    if tot+v*b['h']>c['cap']: continue
    tot+=v*b['h']; keep.append(b)
print(name,len(keep),'of',len(res),'buildings',tot,'blocks',len(roads),'roads',len(water),'waters; biggest',max(b['m'].size for b in keep))
with open(out,'w',encoding='utf-8',newline='\n') as f:
    f.write('// Made by Tools/city.py. Streets and building outlines from OpenStreetMap, simplified and squeezed to fit the game.\n// Map data (c) OpenStreetMap contributors, available under the Open Database License: https://www.openstreetmap.org/copyright\n')
    N=name.capitalize(); pts=lambda p:', '.join('{%.1f, %.1f}'%tuple(a) for a in p)
    f.write(f'static const TArray<FCityRoad> {N}Roads = {{ // width, then the points along it\n'+''.join('\t{%g, {%s}},\n'%(w,pts(q)) for w,q in roads))
    f.write(f'}};\nstatic const TArray<FCityBlock> {N}Blocks = {{ // east, south, turn, cells across and deep, floors, skin, outline\n')
    for b in keep: f.write('\t{%.1f, %.1f, %d, %d, %d, %d, %d, TEXT("%s")},\n'%(b['x'],b['y'],b['yaw'],*b['m'].shape,b['h'],b['k'],''.join('#' if v else '.' for v in b['m'].ravel())))
    f.write(f'}};\nstatic const TArray<TArray<FVector2D>> {N}Water = {{\n'+''.join('\t{%s},\n'%pts(g) for g in water)+'};\n')
if len(sys.argv)>4:
    s=2.6; im=Image.new('RGB',(int((x1-x0)*s),int((y1-y0)*s)),'#dde3d0'); d=ImageDraw.Draw(im); P=lambda p:((p[0]-x0)*s,(p[1]-y0)*s)
    if 'banks' in c: d.rectangle([P((x0,-c['banks'])),P((x1,c['banks']))],fill='#9cc')
    for g in water: d.polygon([P(p) for p in g],fill='#9cc')
    for w,l in roads: d.line([P(p) for p in l],fill='#777',width=int(w*s))
    for b in keep:
        n=b['m'].shape; a=math.radians(b['yaw'])
        for (i,j),v in np.ndenumerate(b['m']):
            if v: d.polygon([P((b['x']+u*math.cos(a)-w*math.sin(a),b['y']+u*math.sin(a)+w*math.cos(a))) for u,w in [((i+e-n[0]/2)*CELL,(j+g-n[1]/2)*CELL) for e,g in((0,0),(1,0),(1,1),(0,1))]],fill=['#a65','#99a','#cc9','#ee9'][b['k']],outline='#422')
        if b['n']: d.text(P((b['x']-8,b['y'])),b['n'][:16].encode('ascii','replace').decode(),fill='black')
    for k in range(-600,601,50): d.text((2,(k-y0)*s),str(k),fill='red'); d.text(((k-x0)*s,2),str(k),fill='red')
    im.save(sys.argv[4])
