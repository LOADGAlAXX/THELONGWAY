from pathlib import Path
import math
OUT=Path(__file__).parent
class Model:
 def __init__(self,name): self.name=name;self.v=[];self.f=[];self.mat=[]
 def add(self,verts,faces,mat):
  base=len(self.v); self.v.extend(verts)
  for face in faces:self.f.append(([i+base for i in face],mat))
 def box(self,c,s,mat):
  x,y,z=c; a,b,d=[q/2 for q in s]
  v=[(x-a,y-b,z-d),(x+a,y-b,z-d),(x+a,y+b,z-d),(x-a,y+b,z-d),(x-a,y-b,z+d),(x+a,y-b,z+d),(x+a,y+b,z+d),(x-a,y+b,z+d)]
  self.add(v,[(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],mat)
 def cyl(self,c,r,h,mat,axis='z',n=12,r2=None):
  x,y,z=c; low=[];high=[]
  for i in range(n):
   t=2*math.pi*i/n; rr=r
   if axis=='z': low.append((x+rr*math.cos(t),y+rr*math.sin(t),z-h/2));high.append((x+(r2 or r)*math.cos(t),y+(r2 or r)*math.sin(t),z+h/2))
   elif axis=='y': low.append((x+rr*math.cos(t),y-h/2,z+rr*math.sin(t)));high.append((x+(r2 or r)*math.cos(t),y+h/2,z+(r2 or r)*math.sin(t)))
  v=low+high; faces=[tuple(range(n-1,-1,-1)),tuple(range(n,2*n))]
  faces += [(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
  self.add(v,faces,mat)
 def prism(self,verts,faces,mat):self.add(verts,faces,mat)
 def write(self):
  mats={'paint':(0.18,.27,.25),'rust':(.32,.17,.10),'rubber':(.055,.06,.055),'metal':(.42,.43,.38),'glass':(.12,.22,.23),'wood':(.42,.32,.20),'roof':(.24,.22,.18),'cloth':(.30,.26,.20),'skin':(.55,.36,.25),'food':(.54,.42,.18),'water':(.12,.34,.42),'label':(.72,.64,.43),'dark':(.09,.10,.09),'cadillac_red':(.36,.10,.07),'ivory':(.65,.59,.45),'chrome':(.58,.60,.56),'whitewall':(.68,.65,.56),'tail_lamp':(.47,.035,.02),'concrete':(.34,.34,.30),'pump':(.50,.45,.32)}
  used={mat for _,mat in self.f}
  mtl=self.name+'.mtl';(OUT/mtl).write_text(''.join(f'newmtl {self.name}_{k}\nKd {a} {b} {c}\nKa {a*.15} {b*.15} {c*.15}\nKs 0.12\nNs 18\n\n' for k,(a,b,c) in mats.items() if k in used))
  lines=[f'mtllib {mtl}\n']+[f'v {x:.4f} {y:.4f} {z:.4f}\n' for x,y,z in self.v]
  lines += [f'vt {(x/1000+0.5):.5f} {(z/1000+0.5):.5f}\n' for x,y,z in self.v]
  cur=None
  for face,mat in self.f:
   if mat!=cur:lines.append('usemtl '+self.name+'_'+mat+'\n');cur=mat
   lines.append('f '+' '.join(f'{i+1}/{i+1}' for i in face)+'\n')
  (OUT/(self.name+'.obj')).write_text(''.join(lines))

def car():
 m=Model('SM_TLW_RoadtripWagon');m.box((0,0,56),(390,170,54),'paint');m.box((20,0,104),(184,148,62),'paint');m.box((20,0,139),(160,142,8),'glass');m.box((0,0,84),(405,174,10),'rust')
 for x in [-125,125]:
  for y in [-89,89]:
   m.cyl((x,y,38),39,20,'rubber','y',16);m.cyl((x,y*1.12,38),18,2,'metal','y',12)
 m.box((198,0,59),(18,184,30),'metal');m.box((-198,0,59),(18,184,30),'rust')
 for y in [-55,55]:m.box((198,y,70),(5,30,18),'label');m.box((-200,y,70),(5,30,15),'rust')
 m.box((-90,0,97),(35,166,22),'metal');m.box((-90,0,111),(16,154,10),'paint')
 m.box((84,0,105),(3,136,35),'dark')
 m.write()
def sedan():
 m=Model('SM_TLW_BrokenSedan');m.box((0,0,45),(370,164,50),'rust');m.box((-124,0,77),(115,158,20),'paint');m.box((130,0,76),(110,158,22),'paint');m.box((0,0,112),(180,135,58),'paint');m.box((0,0,145),(154,128,7),'glass');m.box((12,0,84),(8,160,50),'dark');m.box((200,0,48),(16,178,28),'metal')
 for x in [-120,120]:
  for y in [-86,86]:
   if (x,y)==(120,86):continue
   m.cyl((x,y,34),36,19,'rubber','y',16);m.cyl((x,y*1.12,34),16,2,'metal','y',12)
 m.cyl((120,86,17),18,7,'rust','z',10);m.box((-200,0,50),(12,170,22),'rust');m.write()
def house(name,style):
 m=Model(name);m.box((0,0,95),(360,270,190),'wood');
 # pitched roof triangle prism across Y, ridge along Y
 v=[(-210,-155,190),(0,-155,320),(210,-155,190),(-210,155,190),(0,155,320),(210,155,190)]
 m.prism(v,[(0,1,4,3),(1,2,5,4),(0,3,5,2),(0,2,1),(3,4,5)],'roof')
 m.box((0,-137,72),(92,5,144),'dark');m.box((-112,-138,105),(75,6,75),'glass');m.box((112,-138,105),(75,6,75),'glass')
 for z in [80,170]:m.box((0,-143,z),(100,8,7),'wood')
 m.box((0,-144,72),(6,8,144),'wood');m.box((-112,-145,105),(82,8,7),'metal');m.box((112,-145,105),(82,8,7),'metal')
 m.box((0,0,15),(390,300,18),'rust');m.write()
def character():
 m=Model('SM_TLW_Survivor_DisplayPose')
 # x vertical axis orientation, z vertical coordinate
 m.cyl((0,0,154),24,32,'skin','z',12,r2=22);m.cyl((0,0,182),28,32,'cloth','z',12,r2=25)
 m.box((0,0,119),(49,38,64),'cloth');m.box((0,0,101),(54,42,18),'dark')
 # legs
 for y,dx in [(-14,-7),(14,8)]:
  m.cyl((dx,y,62),12,66,'cloth','z',10,r2=10);m.box((dx+7,y-3,17),(38,24,16),'dark')
 # arms angled impression with segments
 for y,side in [(-28,-1),(28,1)]:
  m.cyl((-4,y,123),10,46,'cloth','z',10,r2=9);m.cyl((-18,y,88),8,38,'skin','z',10,r2=7);m.cyl((-19,y,65),8,15,'skin','z',10)
 # scarf, pack, face details
 m.box((0,21,139),(34,21,48),'rust');m.cyl((0,0,162),26,8,'cloth','z',12);m.box((0,-21,155),(20,4,7),'dark')
 m.write()
def tire():
 m=Model('SM_TLW_SpareTire');m.cyl((0,0,0),48,28,'rubber','y',20);m.cyl((0,-15,0),22,3,'metal','y',12);m.cyl((0,15,0),22,3,'metal','y',12)
 for i in range(10):
  t=2*math.pi*i/10;m.box((45*math.cos(t),0,45*math.sin(t)),(14,32,14),'rubber')
 m.write()
def engine():
 m=Model('SM_TLW_InlineEngine');m.box((0,0,0),(76,66,55),'metal');m.box((0,0,31),(82,63,12),'rust');m.box((0,0,-33),(65,58,14),'dark')
 for x in [-27,-9,9,27]:m.cyl((x,0,43),7,8,'metal','z',10)
 m.cyl((42,0,-4),18,14,'metal','x' if False else 'z',12);m.box((0,-39,0),(54,12,22),'rust');m.write()
def items():
 specs=[('SM_TLW_FuelCan',(0.55,.48,.42)),('SM_TLW_WaterJerrycan',(0.52,.40,.48)),('SM_TLW_CannedFood',(0.28,.27,.42)),('SM_TLW_WaterBottle',(0.22,.22,.48)),('SM_TLW_SupplyBackpack',(0.46,.34,.54)),('SM_TLW_CarBattery',(0.48,.28,.32)),('SM_TLW_Bumper',(0.9,.2,.16)),('SM_TLW_Radiator',(0.56,.44,.12)),('SM_TLW_RoadsideCrate',(0.56,.42,.36)),('SM_TLW_Medkit',(0.42,.30,.24)),('SM_TLW_Toolbox',(0.48,.30,.28)),('SM_TLW_MotorOil',(0.24,.24,.42)),('SM_TLW_SparkPlug',(0.16,.16,.28))]
 for name,size in specs:
  m=Model(name);x,y,z=size
  if 'FuelCan' in name or 'Jerrycan' in name:
   body='rust' if 'Fuel' in name else 'water';m.box((0,0,0),(x*100,y*100,z*100),body);m.box((0,0,z*50),(x*48,y*45,7),'dark');m.cyl((x*25,0,z*55),7,9,'metal','z',10);m.box((0,0,-z*40),(x*78,y*1.1,7),'label')
  elif 'Canned' in name:
   m.cyl((0,0,0),x*50,z*100,'food','z',16);m.cyl((0,0,z*51),x*47,4,'metal','z',16);m.box((0,-x*48,0),(x*10,3,z*42),'label')
  elif 'Bottle' in name:
   m.cyl((0,0,-5),x*48,z*76,'water','z',12,r2=x*35);m.cyl((0,0,z*42),x*24,z*16,'water','z',12,r2=x*24);m.cyl((0,0,z*54),x*23,8,'label','z',12)
  elif 'Backpack' in name:
   m.box((0,0,0),(x*100,y*100,z*100),'cloth');m.box((0,-y*51,0),(x*55,6,z*37),'rust');m.box((0,y*30,0),(x*26,y*30,z*90),'cloth')
  elif 'Medkit' in name:
   m.box((0,0,0),(x*100,y*100,z*100),'label');m.box((0,-y*52,0),(x*28,5,z*67),'rust');m.box((0,-y*54,0),(x*67,5,z*25),'rust');m.box((0,y*52,z*4),(x*38,4,z*55),'cloth')
  elif 'Toolbox' in name:
   m.box((0,0,0),(x*100,y*100,z*78),'rust');m.box((0,0,z*42),(x*72,y*50,z*12),'metal');m.box((0,-y*52,0),(x*90,5,z*12),'metal')
  elif 'MotorOil' in name:
   m.cyl((0,0,-4),x*46,z*75,'rust','z',12,r2=x*42);m.cyl((0,0,z*42),x*22,z*18,'dark','z',12);m.box((0,-x*46,0),(x*5,4,z*38),'label')
  elif 'SparkPlug' in name:
   m.cyl((0,0,-z*18),x*17,z*44,'metal','z',8);m.cyl((0,0,z*16),x*29,z*22,'metal','z',8);m.cyl((0,0,z*38),x*15,z*22,'dark','z',8)
  elif 'Battery' in name:
   m.box((0,0,0),(x*100,y*100,z*100),'dark');m.cyl((-x*27,0,z*51),7,9,'metal','z');m.cyl((x*27,0,z*51),7,9,'rust');m.box((0,-y*51,0),(x*60,4,z*55),'label')
  elif 'Bumper' in name:
   m.box((0,0,0),(x*100,y*100,z*100),'rust');
   for xx in [-x*37,x*37]:m.box((xx,0,-z*70),(10,y*125,z*110),'metal')
  elif 'Radiator' in name:
   m.box((0,0,0),(x*100,y*100,z*100),'metal')
   for xx in range(-22,23,6):m.box((xx,0,0),(2,y*92,z*70),'dark')
  else:
   m.box((0,0,0),(x*100,y*100,z*100),'wood');m.box((0,-y*51,z*18),(x*85,5,7),'rust');m.box((0,-y*51,-z*18),(x*85,5,7),'rust')
  m.write()

def cyl_x(m,c,r,h,mat,n=12):
 x,y,z=c;low=[];high=[]
 for i in range(n):
  t=2*math.pi*i/n; yy=y+r*math.cos(t);zz=z+r*math.sin(t)
  low.append((x-h/2,yy,zz));high.append((x+h/2,yy,zz))
 v=low+high;faces=[tuple(range(n-1,-1,-1)),tuple(range(n,2*n))]
 faces += [(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
 m.add(v,faces,mat)

def wheels(m,xs,rad=42):
 for x in xs:
  for y in [-105,105]:
   m.cyl((x,y,rad),(rad,0,0)[0],24,'rubber','y',20)
   m.cyl((x,y*1.12,rad),rad*.56,5,'chrome','y',16)
   m.cyl((x,y*1.16,rad),rad*.18,6,'metal','y',12)
   m.cyl((x,y*1.10,rad),rad*.80,3,'whitewall','y',20)

def cadillac_miller_meteor():
 m=Model('SM_TLW_Cadillac_MillerMeteor_1959')
 # Long 1959 Cadillac commercial chassis, ambulance coach body and low front cab.
 m.box((0,0,59),(590,196,48),'cadillac_red')
 m.box((140,0,91),(290,200,58),'cadillac_red')
 m.box((192,0,126),(178,184,9),'ivory')
 # Tall coach compartment at the rear, with large side glazing and raised roof.
 m.box((-119,0,121),(318,192,132),'ivory')
 m.box((-119,0,195),(322,198,16),'cadillac_red')
 m.box((-119,0,186),(326,202,5),'chrome')
 # Coach windows remain separate glass panels, leaving a visible interior line.
 for y in [-101,101]:
  m.box((-145,y,135),(132,4,70),'glass');m.box((-9,y,135),(62,4,70),'glass')
  for x in [-213,-76,24]:m.box((x,y*1.03,135),(6,7,82),'chrome')
  m.box((-78,y,89),(270,7,5),'chrome')
 # Cab glass, split windshield and coach partition.
 m.box((111,-100,140),(108,5,57),'glass');m.box((111,100,140),(108,5,57),'glass')
 m.box((106,-104,141),(6,8,66),'chrome');m.box((106,104,141),(6,8,66),'chrome')
 m.box((34,0,144),(5,175,63),'dark')
 # Signature Cadillac tail fins and vertically stacked lamps.
 for y in [-91,91]:
  fin=[(-267,y-5,95),(-302,y-5,122),(-288,y-5,247),(-234,y-5,191),(-228,y+5,95),(-302,y+5,122),(-288,y+5,247),(-234,y+5,191)]
  m.prism(fin,[(0,1,2,3),(4,7,6,5),(0,4,5,1),(1,5,6,2),(2,6,7,3),(3,7,4,0)],'cadillac_red')
  m.box((-283,y,190),(15,15,46),'tail_lamp');m.box((-282,y,140),(13,14,28),'tail_lamp')
 # Front clip: hood, four round headlamps, wide grille and chrome bumpers.
 m.box((239,0,94),(88,190,43),'cadillac_red')
 m.box((289,0,78),(10,154,33),'chrome')
 for y in [-62,-38,38,62]:cyl_x(m,(296,y,112),13,8,'ivory',16)
 m.box((303,0,48),(12,224,17),'chrome');m.box((303,0,66),(8,136,18),'metal')
 for y in [-88,88]:m.box((265,y,64),(35,18,8),'chrome')
 wheels(m,[-171,177],42)
 # Period hubcap ring, side trim and ambulance roof beacons.
 for y in [-101,101]:
  m.box((-10,y,93),(460,5,5),'chrome');m.box((118,y,101),(125,6,5),'ivory')
  m.box((-253,y,112),(8,11,45),'chrome')
 m.box((-91,0,207),(38,62,7),'chrome');m.box((-91,0,218),(15,42,18),'tail_lamp')
 m.box((-197,0,205),(56,72,6),'chrome')
 m.write()

def estate_wagon_1964():
 m=Model('SM_TLW_1964_EstateWagon')
 m.box((0,0,53),(492,190,52),'rust');m.box((95,0,90),(288,188,42),'paint')
 m.box((-116,0,112),(222,186,78),'paint');m.box((-116,0,155),(224,192,8),'roof')
 m.box((105,0,125),(172,178,74),'paint');m.box((105,0,164),(178,184,7),'roof')
 for y in [-97,97]:
  m.box((-117,y,126),(178,4,48),'glass');m.box((100,y,126),(160,4,48),'glass')
  m.box((-18,y*1.03,126),(5,7,60),'chrome');m.box((18,y*1.03,90),(7,8,32),'chrome')
  m.box((0,y,65),(435,5,5),'wood')
 m.box((251,0,69),(10,206,25),'chrome');m.box((-251,0,66),(10,204,21),'rust')
 m.box((258,0,99),(5,178,13),'chrome');m.box((-258,0,104),(5,178,13),'tail_lamp')
 wheels(m,[-155,166],39)
 m.box((270,0,51),(8,218,14),'chrome')
 m.write()

def pickup_1967():
 m=Model('SM_TLW_1967_Pickup')
 m.box((0,0,53),(505,192,52),'rust');m.box((145,0,89),(215,194,44),'cadillac_red')
 # Cab, two-door glazing and simple open pickup bed.
 m.box((45,0,129),(186,190,112),'paint');m.box((45,0,186),(192,196,9),'roof')
 for y in [-98,98]:
  m.box((36,y,143),(104,4,61),'glass');m.box((111,y,133),(5,9,92),'chrome')
  m.box((-177,y,83),(112,8,64),'rust');m.box((-177,y*1.03,120),(112,7,7),'chrome')
 m.box((-202,0,92),(8,174,62),'rust');m.box((-256,0,60),(10,210,21),'chrome')
 m.box((254,0,64),(10,210,22),'chrome');m.box((266,0,89),(8,128,30),'chrome')
 for y in [-70,-48,48,70]:cyl_x(m,(273,y,115),11,7,'ivory',12)
 wheels(m,[-170,164],41)
 for y in [-97,97]:m.box((-44,y,91),(370,5,5),'chrome')
 m.write()

def front_wall(m,y,zbase,height=240):
 # Panelized front wall with a real entry opening and two open window bays.
 xs=[-205,-158,-82,-38,38,82,158,205]
 zs=[zbase,zbase+30,zbase+105,zbase+165,zbase+height]
 for i in range(len(xs)-1):
  for j in range(len(zs)-1):
   x0,x1=xs[i],xs[i+1];z0,z1=zs[j],zs[j+1]
   door=x0>=-38 and x1<=38 and z1<=zbase+165
   win=(x0>=-158 and x1<=-82 or x0>=82 and x1<=158) and z0>=zbase+105 and z1<=zbase+165
   if not door and not win:m.box(((x0+x1)/2,y,(z0+z1)/2),(x1-x0,14,z1-z0),'wood')
 # Sills and narrow trim only: the openings remain physically open.
 for x in [-120,120]:m.box((x,y-4,zbase+101),(80,8,5),'metal')

def upper_wall(m,y,zbase,height=240):
 # Upper story has windows but no ground-floor entry cutout.
 xs=[-205,-158,-82,82,158,205];zs=[zbase,zbase+30,zbase+105,zbase+165,zbase+height]
 for i in range(len(xs)-1):
  for j in range(len(zs)-1):
   x0,x1=xs[i],xs[i+1];z0,z1=zs[j],zs[j+1]
   win=(x0>=-158 and x1<=-82 or x0>=82 and x1<=158) and z0>=zbase+105 and z1<=zbase+165
   if not win:m.box(((x0+x1)/2,y,(z0+z1)/2),(x1-x0,14,z1-z0),'wood')
 for x in [-120,120]:m.box((x,y-4,zbase+101),(80,8,5),'metal')

def story_house(name,floors=1):
 m=Model(name);floor_h=250;depth=330
 m.box((0,0,9),(420,depth,18),'rust')
 for floor in range(floors):
  z0=floor*floor_h
  if floor==0:front_wall(m,-depth/2+7,z0,floor_h)
  else:upper_wall(m,-depth/2+7,z0,floor_h)
  m.box((0,depth/2-7,z0+floor_h/2),(420,14,floor_h),'wood')
  for x in [-203,203]:m.box((x,0,z0+floor_h/2),(14,depth,floor_h),'wood')
  # Interior divider with a door gap, plus a small kitchen counter and a shelf.
  m.box((-65,0,z0+floor_h/2),(14,depth-48,floor_h),'wood')
  m.box((-65,0,z0+40),(20,74,80),'dark')
  m.box((91,43,z0+52),(118,54,24),'wood');m.box((91,43,z0+75),(112,49,6),'metal')
  m.box((-145,74,z0+110),(54,28,150),'rust');m.box((-145,74,z0+188),(60,35,8),'wood')
 if floors==1:
  m.box((0,0,280),(430,344,18),'rust')
  # Small gabled roof with eaves.
  v=[(-230,-180,288),(0,-180,405),(230,-180,288),(-230,180,288),(0,180,405),(230,180,288)]
  m.prism(v,[(0,1,4,3),(1,2,5,4),(0,3,5,2),(0,2,1),(3,4,5)],'roof')
  for x in [-175,175]:m.box((x,0,228),(10,360,18),'chrome')
  m.box((-125,111,354),(48,42,104),'concrete')
 else:
  m.box((0,0,258),(420,330,16),'wood')
  # Upper story room partition and floor slab.
  for x in [-120,120]:m.box((x,-165,390),(68,7,66),'glass')
  m.box((-65,0,385),(14,285,250),'wood')
  m.box((0,0,518),(430,344,16),'rust')
  v=[(-230,-180,526),(0,-180,655),(230,-180,526),(-230,180,526),(0,180,655),(230,180,526)]
  m.prism(v,[(0,1,4,3),(1,2,5,4),(0,3,5,2),(0,2,1),(3,4,5)],'roof')
  # Attached outside stair and landing for a lived-in upper floor.
  for i in range(10):m.box((-244,115,24+i*24),(55,68,8), 'rust')
  m.box((-235,115,128),(12,72,210),'metal')
  m.box((-212,115,248),(66,100,12),'wood')
  m.box((-125,120,600),(42,38,93),'concrete')
 m.write()

def gas_station():
 m=Model('SM_TLW_GasStation')
 # Low shop shell beneath a broad roadside canopy; visible interior through bays.
 m.box((0,0,10),(430,310,20),'concrete')
 m.box((-90,0,118),(220,245,206),'wood')
 # Shop door opening and broad open front display bay.
 m.box((-90,-127,42),(205,12,64),'wood');m.box((-90,-127,209),(205,12,24),'wood')
 for x in [-196,-42]:m.box((x,-127,127),(12,12,142),'metal')
 m.box((-90,0,226),(238,267,16),'roof')
 m.box((-90,-135,153),(12,7,45),'chrome');m.box((-90,-137,153),(5,3,37),'glass')
 m.box((-95,-84,88),(156,40,12),'metal')
 for i in range(4):m.box((-190+i*37,80,145),(22,18,105),'rust')
 # Flat concrete canopy, posts, fascia and two weathered pumps.
 m.box((112,0,280),(470,390,24),'roof')
 for x in [-80,280]:
  for y in [-155,155]:m.box((x,y,150),(18,18,260),'metal')
 m.box((112,-199,271),(470,10,39),'cadillac_red')
 for x in [30,180]:
  m.box((x,-25,54),(42,44,96),'pump');m.box((x,-25,110),(34,8,24),'glass')
  m.box((x,-25,125),(17,6,12),'label');m.cyl((x+22,0,46),5,27,'metal','z',10)
  m.box((x+32,0,41),(5,4,48),'dark')
 # Broken sign with an old station emblem and a single service bay.
 m.box((313,0,405),(10,12,224),'metal');m.box((313,0,475),(18,86,52),'cadillac_red')
 m.box((324,0,476),(5,70,30),'label');m.box((290,125,94),(100,12,150),'dark')
 m.write()

car();sedan();house('SM_TLW_RoadsideHouse','house');house('SM_TLW_RoadsideShack','shack');character();tire();engine();items()
cadillac_miller_meteor();estate_wagon_1964();pickup_1967()
story_house('SM_TLW_House_Interior_SingleStory',1);story_house('SM_TLW_House_Interior_MultiStory',2);gas_station()
