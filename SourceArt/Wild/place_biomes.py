"""Run once in the fully loaded UE editor level before saving the foliage actors."""
import unreal as u
e=u.get_editor_subsystem(u.EditorActorSubsystem)
actors={a.get_actor_label():a for a in e.get_all_level_actors()}
assert 'TLW Country Road' in actors and not any(isinstance(a,u.InstancedFoliageActor) for a in actors.values())
land=actors["Landscape"]
ignore=[a for k,a in actors.items() if not k.startswith("Landscape")]
def trace(x,y):
 return u.SystemLibrary.line_trace_single(land,(x,y,9000),(x,y,-9000),u.TraceTypeQuery.TRACE_TYPE_QUERY1,True,ignore,u.DrawDebugTrace.NONE,False)
import random,math,bisect
route=[[-90720,-4705.787],[-85721.519,-4822.097],[-80724.376,-4988.821],[-75728.074,-5181.048],[-70731.77,-5373.913],[-65734.636,-5542.551],[-60736.2,-5662.053],[-55736.69,-5707.447],[-50737.379,-5653.772],[-45740.96,-5476.239],[-40751.46,-5157.036],[-35772.111,-4711.523],[-30802.664,-4165.004],[-25841.981,-3542.355],[-20887.932,-2867.981],[-15937.696,-2165.903],[-10988.111,-1459.92],[-6035.96,-773.789],[-1078.279,-131.432],[3880.908,487.66],[8834.285,1157.594],[13782.839,1857.614],[18730.258,2564.007],[23680.194,3253.109],[28635.844,3901.069],[33599.864,4483.706],[38573.91,4976.356],[43558.331,5353.86],[48551.506,5592.811],[53549.752,5697.627],[58549.503,5692.499],[63548.658,5602.334],[68546.333,5452.117],[73542.89,5266.788],[78539.115,5071.223],[83535.882,4890.28],[88533.864,4748.85],[90720,4705.787]]
def road_y(x):
 i=max(1,min(len(route)-1,bisect.bisect(route,[x])))
 a,b=route[i-1]
 c,d=route[i]
 return b+(x-a)*(d-b)/(c-a)

def mix(value):
 value &= 0xffffffff
 value=((value^(value>>16))*0x7feb352d)&0xffffffff
 value=((value^(value>>15))*0x846ca68b)&0xffffffff
 return value^(value>>16)

def tree_rotation(x,y,species):
 # Match TLWBiomes::TreeRotation. Named fields avoid the positional roll axis.
 key=mix(mix(math.floor(x+.5)^13743)^math.floor(y+.5))
 fallen=species=='Pine' and abs(y)>10000 and mix(key)%1000==0
 return u.Rotator(yaw=(key&0xffff)*360/65536, pitch=82 if fallen else 0, roll=0)

def scatter():
 rng=random.Random(13743)
 points={key:[] for key in ('Oak','Pine','Boulder','Rock')}
 clearings=[(a.get_actor_location().x,a.get_actor_location().y) for k,a in actors.items() if 'Supply' in k or 'Start' in k]
 counts={}
 for i in range(-130,130):
  for j in range(-130,130):
   x=(i+rng.uniform(.14,.86))*1540
   y=(j+rng.uniform(.14,.86))*1540
   if abs(x)<92300 and abs(y-road_y(x))<1250: continue
   if any((x-a)**2+(y-b)**2<1900**2 for a,b in clearings): continue
   h=trace(x,y)
   if not h: continue
   z=h.to_tuple()[5].z
   exposure=z+340*math.sin(y/17400)+170*math.cos(x/9800)
   patch=math.cos(x/3100+y/5100)*math.sin(y/3700)+.4*math.cos(x/1300)
   if exposure>1000:
    zone,rate,mix='Rocky upland',.46,(.02,.23,.55)
   elif exposure>280:
    zone,rate,mix='Pine forest',.86,(.05,.86,.93)
   elif exposure>-430:
    zone,rate,mix='Meadow',.16,(.36,.41,.5)
   else:
    zone,rate,mix='Oak woodland',.66,(.76,.86,.91)
   if rng.random()>rate+.28*patch: continue
   n=('Oak','Pine','Boulder','Rock')[bisect.bisect(mix,rng.random())]
   counts[zone]=counts.get(zone,0)+1
   s=rng.uniform(.64,1.34) if n in ('Pine','Oak') else rng.uniform(.48,1.75)
   # Consume the original yaw draw even for trees to preserve all later placements.
   yaw=rng.uniform(-180,180)
   rotation=tree_rotation(x,y,n) if n in ('Pine','Oak') else u.Rotator(yaw=yaw)
   points[n].append(u.Transform(location=(x,y,z-3),rotation=rotation,scale=(s,s,s*rng.uniform(.78,1.25))))
 return points,counts
points,counts=scatter()
for n,transforms in points.items():
 ft=u.EditorAssetLibrary.load_asset('/Game/TLW/Wild/FT_TLW_'+n)
 u.InstancedFoliageActor.add_instances_and_wait(land,ft,transforms)

