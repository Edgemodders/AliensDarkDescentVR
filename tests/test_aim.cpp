#define NOMINMAX
#include <cstdio>
#include "aim.hpp"
static int bad=0; static void is(const char*n,bool ok){bad+=!ok;printf("%s %s\n",ok?"PASS":"FAIL",n);}
static bool n_(float a,float b,float e=.003f){return std::abs(a-b)<e;}
static Q4 ry(float d){d*=3.14159265f/360;return{std::cos(d),0,std::sin(d),0};}
static float off_line(V3 eye,V3 a,V3 b){V3 p=a-eye,q=b-eye;float c=dot(p,q)/std::sqrt(dot(p,p)*dot(q,q));return std::acos(std::min(1.f,c))*57.2958f;}
int main(){
  const Q4 I{1,0,0,0}; const V3 O{0,1.6f,0}; const float W=5,H=2.8125f; // 90 degree view, 16:9
  auto board=[&](float s,float p=-50,Q4 r={1,0,0,0}){return Sheet::make({0,1.6f,0},r,p,s,W*s/2.5f,H*s/2.5f);};
  { Aim a; auto P=Sheet::make(O,I,-50,2.5f,W,H); bool ok=true; for(float u=.05f;u<1;u+=.15f)for(float v=.05f;v<1;v+=.15f){a.hud={u,v};a.resolve(false,O,P,board(2.5f));ok&=a.on==Aim::On::World&&n_(a.mouse.u,u)&&n_(a.mouse.v,v);} is("HUD matched to the board: mouse = crosshair",ok); }
  { auto P=Sheet::make(O,I,-50,2.5f,W,H); auto c=P.centre-O; is("panel really is 50 degrees down",n_(std::atan2(c.y,-c.z)*57.2958f,-50,.01f)); }
  { // the point of it all: from anywhere you sit, crosshair and marker are on one line
    bool ok=true; int world=0; float worst=0;
    for(float pitch:{-14.f,-28.f,-40.f})for(float side:{-.3f,0.f,.42f})for(float s:{1.2f,2.f,3.5f})for(V3 eye:{V3{0,1.6f,0},V3{.4f,1.5f,.1f},V3{-.3f,1.75f,-.2f}})for(float yaw:{0.f,35.f})
      for(float u=0;u<=1;u+=.1f)for(float v=0;v<=1;v+=.1f){Aim a; a.hud={u,v}; auto P=Sheet::make(O,ry(yaw),pitch,2.5f,W,H,side); auto B=board(s,-50,ry(yaw)); a.resolve(false,eye,P,B); if(a.on!=Aim::On::World)continue; world++; float e=off_line(eye,P.at(a.hud),B.at(a.mouse)); worst=std::max(worst,e); ok&=e<.06f;}
    printf("     %d spots checked, worst gap %.3f degrees\n",world,worst); is("raised HUD: crosshair and marker always line up",ok&&world>3000); }
  { Aim a; auto P=Sheet::make(O,I,-28,2.5f,W,H); auto B=board(2.5f); a.hud={.5f,.02f}; a.resolve(false,O,P,B); is("top of the HUD, no board behind: nothing",a.on==Aim::On::Nothing);
    a.resolve(true,O,P,B); is("on a button: mouse = crosshair",a.on==Aim::On::Hud&&n_(a.mouse.v,.02f)); a.hud={.5f,.7f}; a.resolve(true,O,P,B); is("button in front of the board wins",a.on==Aim::On::Hud&&n_(a.mouse.v,.7f)); }
  { Aim a; auto P=Sheet::make(O,I,-14,2.5f,W,H); auto B=board(2.5f); for(int i=0;i<400;i++)a.move(0,.01f,O,P,B); a.resolve(false,O,P,B); is("can aim below the HUD, to the near edge of the board",a.hud.v>1&&a.on==Aim::On::World&&a.mouse.v>.98f);
    for(int i=0;i<900;i++)a.move(0,-.01f,O,P,B); is("...and all the way back up",n_(a.hud.v,0)); for(int i=0;i<900;i++)a.move(.01f,0,O,P,B); is("stops at the side",a.hud.u<=1.0001f); }
  { Aim a; const V3 eye{.3f,1.5f,0}; auto P=Sheet::make(O,I,-28,2.5f,W,H,.4f); auto B=board(1.8f); a.from_mouse({.4f,.3f},eye,P,B); a.resolve(false,eye,P,B); is("after dragging the map: same spot",a.on==Aim::On::World&&n_(a.mouse.u,.4f)&&n_(a.mouse.v,.3f)); }
  { UV o{}; auto B=board(2.5f); is("looking away is handled",!B.cross_line(O,O-(B.centre-O),o)); }
  { HoldKey k; k.press(1000); k.press(1050); is("tap goes to the game",!k.held(1100)&&k.release(1100)); k.press(2000); is("hold is ours",k.held(2200)&&!k.release(2200)&&!k.held(3000)); }
  printf("%s (%d failed)\n",bad?"FAILED":"ALL PASSED",bad); return bad; }
