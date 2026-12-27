import sys, math
from lupa import lua54
src=open(sys.argv[1],encoding='utf8').read()
L=lua54.LuaRuntime(unpack_returned_tuples=True)
L.execute(r'''
LOG={}; MODS={UI_Distance="2.5"}; TICK=nil; RESET=nil; ALIVE={}; MOVES={}; VIS={}; SPAWNED=0
MODE="map"; FOV=50; next_addr=1
Vector3f={new=function(x,y,z) return {X=x,Y=y,Z=z} end}
StructObject={new=function(s) assert(s,"nil struct"); return {Rotation={}, ImpactPoint=HIT} end}
HIT={X=5,Y=6,Z=7}; OVERUI=false; ESC=false; MISSION=true; KIND="Generic"; OFFSET=0; COLOR=nil
local function obj(name,methods) local o={name=name,addr=next_addr}; next_addr=next_addr+1; ALIVE[o]=true
  function o:get_address() return self.addr end
  function o:get_full_name() return self.name end
  function o:get_class() return {get_full_name=function() return "Class "..name end, find_function=function(_,n) if (methods or {})[n] and not (n=="GetTMMainGUI" and not MISSION) then return {get_child_properties=function() return nil end} end end} end
  function o:call(n,...) local m=(methods or {})[n]; if m then return m(self,...) end return nil end
  function o:get_class_default_object() return self end
  return o end
mk=obj
mesh=function() return obj("mesh",{K2_SetWorldLocation=function(s,v,sw,h,t) assert(type(h)=="table"); MOVES[#MOVES+1]=v end,
  SetVisibility=function(s,v) VIS[#VIS+1]=v end,
  CreateAndSetMaterialInstanceDynamicFromMaterial=function(s,i,m) assert(m); return obj("mid",{K2_GetVectorParameterValue=function() return {R=1,G=.8,B=0} end,SetVectorParameterValue=function(s,n,c) assert(n=="Color"); COLOR=c end}) end}) end
actor=function() return obj("actor",{AddComponentByClass=function() return mesh() end,K2_DestroyActor=function(s) ALIVE[s]=nil end}) end
world=obj("world")
local reg={}
reg["Class /Script/Engine.GameplayStatics"]=obj("GS",{BeginDeferredActorSpawnFromClass=function(s,w,c,t,m,o) assert(w and c and t.Rotation.W==1.0); SPAWNED=SPAWNED+1; LAST=actor(); return LAST end})
reg["Class /Script/AssetRegistry.AssetRegistryHelpers"]=obj("ARH",{GetAsset=function(s,d) assert(d.AssetName and d.PackageName and d.PackagePath); return obj(d.ObjectPath) end})
for _,n in ipairs{"Class /Script/Engine.Actor","Class /Script/Engine.StaticMeshComponent","ScriptStruct /Script/CoreUObject.Transform","ScriptStruct /Script/CoreUObject.AssetData","ScriptStruct /Script/Engine.HitResult","ScriptStruct /Script/CoreUObject.Vector2D","ScriptStruct /Script/CoreUObject.LinearColor"} do reg[n]=obj(n) end
pc=obj("pc",{GetCursorLocation=function() if MODE=="map" or MODE=="crate" then return {X=100,Y=200,Z=30} elseif MODE=="menu" then return {X=0,Y=0,Z=0} elseif MODE=="throw" then error("boom 100%") end end,
  GetHitResultUnderCursorByChannel=function() return MODE=="trace" or MODE=="throw" or MODE=="crate" end,
  GetTMMainGUI=function() return {} end, IsEscapeMenuVisible=function() return ESC end})
function pc_extra(o) end
SCALE=1; reg["Class /Script/UMG.SlateBlueprintLibrary"]=obj("SBL",{TransformScalarLocalToAbsolute=function() return SCALE end})
reg["Class /Script/Tinda_Widget.Tinda_UserWidget"]=obj("Tinda",{IsCursorHoverClickBlockerWidget=function() return OVERUI end})
newcursor=function() CURSOR=obj("WBP_Cursor_Keyboard_C",{SetRenderTranslation=function() error("outer frame must not be used") end}); if CURSORS then CURSORS[#CURSORS+1]=CURSOR end; CURSOR.WS_Cursor=obj("ws",{SetRenderTranslation=function(s,v) OFFSET=v.X or 0; OFFY=v.Y or 0; SETS=(SETS or 0)+1 end,GetActiveWidget=function() return obj("WBP_Cursor_Keyboard_"..KIND) end}) end
CURSORS={}
newcursor()
reg["Class /Script/ASF.CursorKeyboardrWidget"]={get_objects_matching=function(self,d) assert(d==false); return CURSORS end}
SCALE=1; reg["Class /Script/UMG.SlateBlueprintLibrary"]=obj("SBL",{TransformScalarLocalToAbsolute=function() return SCALE end})
OTHER=0; local mapcur=obj("WBP_Map_Cursor_C"); mapcur.WidgetTree={RootWidget=obj("root",{SetRenderTranslation=function(s,v) OTHER=v.X or 0 end})}
pc.MenuCursorClass={get_objects_matching=function() return {mapcur} end}
GI=obj("gi",{GetCursorKeyboardrWidget=function() return CURSOR end})
pc.PlayerCameraManager=obj("cam",{GetCameraLocation=function() return {X=100,Y=-800,Z=1030} end,GetFOVAngle=function() return FOV end})
PC=pc
UEVR_UObjectHook={activate=function() end,exists=function(o) return ALIVE[o]==true end}
uevr={api={find_uobject=function(s,n) return reg[n] end,get_player_controller=function() return PC end,get_engine=function() return {GameViewport={World=world},GameInstance=GI} end},
 params={functions={log_info=function(m) LOG[#LOG+1]=m end},vr={get_ui_width=function() return 3840 end,get_ui_height=function() return 2160 end,
  get_mod_value=function(self,k) return MODS[k]..string.rep("\0",20) end,set_mod_value=function(k,v) assert(type(v)=="string"); MODS[k]=v end}},
 sdk={callbacks={on_pre_engine_tick=function(f) TICK=f end,on_lua_event=function(f) EVENT=f end,on_script_reset=function(f) RESET=f end}}}
''')
L.execute(src); g=L.globals(); bad=False
def run(n):
    for _ in range(n): g.TICK(None,1/60)
def check(name,ok):
    global bad; bad=bad or not ok; print(('PASS ' if ok else 'FAIL ')+name)
def last(t): return t[len(t)]
def want(f): return 2*2.5*math.tan(math.radians(f/2))*9/16
g.MODE='menu'; run(120); check('no marker in main menu',g.SPAWNED==0)
g.MODE='map'; run(60); check('one marker in mission',g.SPAWNED==1)
m=last(g.MOVES); check('marker follows mouse',(m.X,m.Y,m.Z)==(100,200,38))
check(f'UI fitted ({g.MODS["UI_Size"]} m)',abs(float(g.MODS['UI_Size'])-want(50))<.002)
g.MODE='menu'; run(5); check('hides with no target',last(g.VIS) is False)
g.MODE='trace'; run(5); m=last(g.MOVES); check('falls back to engine trace',(m.X,m.Z)==(5,15) and last(g.VIS) is True)
g.MODE='throw'; run(300); check('error logged once, no crash',sum('boom' in x for x in g.LOG.values())==1)
g.MODE='map'; L.execute('world=mk("world2")'); run(400); check('new marker after level change',g.SPAWNED==2)
g.FOV=70; run(60); check('UI refits when FOV changes',abs(float(g.MODS['UI_Size'])-want(70))<.002)

def ptr(s): g.EVENT('DarkDescentPointer',s); run(2)
hid=lambda: g.OFFSET>10000
ball=lambda: last(g.VIS) is True
at=lambda x,y: abs(g.OFFSET-x)<.01 and abs(g.OFFY-y)<.01
check('before the plugin speaks: plain cursor and marker',at(0,0) and ball())
ptr('aim;300;-40'); check('aiming: crosshair in line, marker shown',at(300,-40) and ball())
check('the map cursor is moved too',abs(g.OTHER-300)<.01)
ptr('aim;-120;75'); check('follows every frame',at(-120,75))
g.SCALE=1.5; ptr('aim;150;-60'); check('Windows display scaling handled',at(100,-40)); g.SCALE=1
ptr('aim;-;-'); check('aiming below the HUD: marker only',hid() and ball())
ptr('hud'); check('on a HUD button: crosshair only',at(0,0) and not ball())
ptr('menu'); check('menu or map: crosshair only',at(0,0) and not ball())
ptr('rotate'); check('turning the camera: neither',hid() and not ball())
ptr('drag'); check('dragging the map: marker only',hid() and ball())
ptr('down'); check('adjusting the HUD: marker only',hid() and ball())
ptr('flat'); check('flat screen: both, as in the normal game',at(0,0) and ball())
ptr('aim;10;10'); g.MODE='menu'; run(2); check('no spot under the mouse: marker hidden',not ball()); g.MODE='map'; run(2); check('...and it returns',ball())
g.EVENT('SomethingElse','menu'); run(2); check('other events ignored',ball())
n=g.SETS; v=len(g.VIS); run(60); check('steady when nothing changes',g.SETS-n<=6 and len(g.VIS)==v)
ptr('rotate'); L.execute('newcursor(); OFFSET=0'); run(2); check('new cursor after the map: handled at once',hid())
L.execute('OFFSET=0; OTHER=0'); run(40); check('a cursor the game reset is caught again',hid() and g.OTHER>10000); ptr('flat')
for k,rgb in (('Interact',(.05,1,.1)),('Interact_Fail',(1,.03,.02)),('Skill_Success',(.05,.4,1)),('Movement_Success',(1,.6,0)),('Movement_Fail',(1,.03,.02)),('Generic',(1,.6,0))):
    g.KIND=k; run(2); c=g.COLOR; check('marker colour for '+k,(c.R,c.G,c.B)==rgb)
g.MODE='crate'; L.execute('HIT={X=100,Y=100,Z=130}'); run(2); m=last(g.MOVES); check('marker sits on a crate in front',(m.Y,m.Z)==(100,138))
L.execute('HIT={X=100,Y=-200,Z=430}'); run(2); m=last(g.MOVES); check('hidden ceiling ignored',(m.Y,m.Z)==(200,38))
L.execute('HIT={X=100,Y=260,Z=-30}'); run(2); m=last(g.MOVES); check('hit behind the target ignored',(m.Y,m.Z)==(200,38))
check('only the deliberate error was logged',sum('ERROR' in x for x in g.LOG.values())<=2); hold=g.CURSOR
g.PC=None; run(5); g.RESET(); check('reset removes marker',not g.UEVR_UObjectHook.exists(g.LAST))
check('reset brings crosshair back',g.OFFSET==0)
print('--- log'); print('\n'.join(g.LOG.values())); sys.exit(bad)
