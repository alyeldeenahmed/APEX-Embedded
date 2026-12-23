import pcbnew as p
from pathlib import Path
import csv,heapq,json,math
R=Path(__file__).resolve().parent;G=.635
b=p.BOARD();b.SetCopperLayerCount(2)
# Circuit subset intentionally excludes unresolved power chain and high-current Pi/ESC nets.
rows=list(csv.DictReader((R/'connection_schedule.csv').open(encoding='utf-8-sig')))
include={'U2','J4','J5','J6','J7','R1','R2','R3','R4','R5','C1'}
netnames=sorted({r['Net'] for r in rows if r['Reference'] in include})
nets={}
for n in netnames:
 net=p.NETINFO_ITEM(b,n);b.Add(net);nets[n]=net
assign={(r['Reference'],r['Logical_pin']):r['Net'] for r in rows if r['Reference'] in include}
pads=[];fps=[]
def xy(x,y):return p.VECTOR2I(p.FromMM(x*G),p.FromMM(y*G))
def fp(ref,value,x,y,locations):
 f=p.FOOTPRINT(b);f.SetReference(ref);f.SetValue(value);f.SetPosition(xy(x,y))
 for number,dx,dy in locations:
  pad=p.PAD(f);pad.SetNumber(str(number));pad.SetAttribute(p.PAD_ATTRIB_PTH)
  pad.SetShape(p.PAD_SHAPE_CIRCLE);pad.SetSize(p.VECTOR2I(p.FromMM(1.7),p.FromMM(1.7)))
  pad.SetDrillSize(p.VECTOR2I(p.FromMM(.8),p.FromMM(.8)));pad.SetLayerSet(p.PAD.PTHMask())
  pad.SetPosition(xy(x+dx,y+dy));name=assign.get((ref,str(number)))
  if name:pad.SetNet(nets[name])
  f.Add(pad);pads.append((ref,str(number),x+dx,y+dy,name))
 f.Reference().SetPosition(xy(x,y-5));f.Reference().SetTextSize(p.VECTOR2I(p.FromMM(1),p.FromMM(1)))
 f.Value().SetVisible(False);b.Add(f);fps.append(f)
fp('U2','SN74AHCT125N',170,62,[(str(i+1),0,i*4) for i in range(7)]+[(str(14-i),12,i*4) for i in range(7)])
fp('J4','ESP cable interface NOT board socket',137,25,[(s,0,i*4) for i,s in enumerate(['3V3','GND','GPIO8','GPIO9','GPIO4','GPIO5','GPIO6','GPIO15','GPIO16'])])
fp('J5','IMU cable / module VCC HOLD',242,25,[(str(i+1),0,i*4) for i in range(6)])
fp('J6','Wheel sensor HOLD',242,69,[(str(i+1),0,i*4) for i in range(4)])
fp('J7','Actuator signals',242,122,[(str(i+1),0,i*4) for i in range(3)])
for ref,value,x,y in [('R1','10k',160,38),('R2','10k',160,114),('R3','220R',205,66),('R4','220R',205,94),('R5','4k7 conditional',218,51)]:fp(ref,value,x,y,[('1',0,0),('2',12,0)])
fp('C1','100nF',186,52,[('1',0,0),('2',4,0)])
# Explicit low-current supply link only; not a finished source or Pi power connector.
assign[('J9','1')]='5V_ELEC';assign[('J9','2')]='GND'
fp('J9','PROTECTED LOGIC SUPPLY ONLY',140,140,[('1',0,0),('2',4,0)])
occ={};padcells={};paths=[]
def mark(cx,cy,layer,name,radius):
 for dx in range(-radius,radius+1):
  for dy in range(-radius,radius+1):
   if dx*dx+dy*dy<=radius*radius:
    key=(cx+dx,cy+dy,layer)
    occ.setdefault(key,set()).add(name)
for ref,num,x,y,n in pads:
 for layer in (0,1):mark(x,y,layer,n or 'NC:'+ref+num,2)
 if n:padcells.setdefault(n,[]).append((x,y))
def allowed(node,net):
 x,y,l=node
 return 130<=x<=252 and 12<=y<=151 and not (occ.get(node,set())-{net})
def route(start,targets,net):
 heap=[(0,0,start)];dist={start:0};prev={}
 while heap:
  _,cost,a=heapq.heappop(heap)
  if cost!=dist[a]:continue
  if a in targets:
   result=[a]
   while a in prev:a=prev[a];result.append(a)
   return result[::-1]
  x,y,l=a
  for nxt,extra in [((x+1,y,l),1),((x-1,y,l),1),((x,y+1,l),1),((x,y-1,l),1),((x,y,1-l),12)]:
   if not allowed(nxt,net):continue
   if nxt[2]!=l and any(not allowed((x+dx,y+dy,ll),net) for ll in (0,1) for dx,dy in [(0,0),(1,0),(-1,0),(0,1),(0,-1)]):continue
   c=cost+extra
   if c<dist.get(nxt,1e9):
    dist[nxt]=c;prev[nxt]=a
    h=min(abs(nxt[0]-t[0])+abs(nxt[1]-t[1]) for t in targets)
    heapq.heappush(heap,(c+h,c,nxt))
 raise RuntimeError('No path '+net)
for name,points in sorted(padcells.items(),key=lambda kv:(kv[0]=='GND',len(kv[1]))):
 tree={(points[0][0],points[0][1],l) for l in (0,1)}
 for x,y in points[1:]:
  path=route((x,y,0),tree,name);paths.append((name,path))
  for a,bb in zip(path,path[1:]):
   if a[2]!=bb[2]:
    if any(px==a[0] and py==a[1] for _,_,px,py,_ in pads):continue
    v=p.PCB_VIA(b);v.SetPosition(xy(a[0],a[1]));v.SetWidth(p.FromMM(.6));v.SetDrill(p.FromMM(.3));v.SetViaType(p.VIATYPE_THROUGH);v.SetLayerPair(p.F_Cu,p.B_Cu);v.SetNet(nets[name]);b.Add(v)
   else:
    t=p.PCB_TRACK(b);t.SetStart(xy(a[0],a[1]));t.SetEnd(xy(bb[0],bb[1]));t.SetWidth(p.FromMM(.25));t.SetLayer(p.F_Cu if a[2]==0 else p.B_Cu);t.SetNet(nets[name]);b.Add(t)
  for xx,yy,ll in path:mark(xx,yy,ll,name,1)
  tree.update(path);tree.update({(x,y,l) for l in (0,1)})
# Draft rectangular outline, intentionally not a claimed chassis fit.
for a,c in [((0,0),(260,0)),((260,0),(260,160)),((260,160),(0,160)),((0,160),(0,0))]:
 s=p.PCB_SHAPE();s.SetShape(p.SHAPE_T_SEGMENT);s.SetStart(xy(*a));s.SetEnd(xy(*c));s.SetLayer(p.Edge_Cuts);s.SetWidth(p.FromMM(.05));b.Add(s)
def text(s,x,y,size=1.3,layer=p.F_SilkS):
 t=p.PCB_TEXT(b);t.SetText(s);t.SetPosition(xy(x,y));t.SetTextSize(p.VECTOR2I(p.FromMM(size),p.FromMM(size)));t.SetLayer(layer);t.SetTextThickness(p.FromMM(.18));b.Add(t)
text('APEX DRAFT - DO NOT FABRICATE',130,6,1.5)
text('POWER AREA RESERVED\nNO POWER CIRCUIT HERE YET\n\nRegulator / cutoff / OVP\nF2-F3 / rated connectors\n\nNo Pi or motor current routing',64,80,1.8,p.Dwgs_User)
text('Interface copper only / 0.25 mm\nProtected 5 V source not implemented',190,154,1,p.Dwgs_User)
p.SaveBoard(str(R/'APEX_Interface_Routed_DRAFT.kicad_pcb'),b)
(R/'routing_manifest.json').write_text(json.dumps(dict(grid_mm=G,outline_mm=[260*G,160*G],outline_status='provisional; NOT car dimensions',trace_width_mm=.25,pads=pads,paths=paths,scope='interface only; power area empty; no manufacturing release'),indent=2))
print('Created board with',len(pads),'pads and',len(paths),'routed branches.')
