#define NOMINMAX
#include <cstdio>
#include <cstring>
#include "hud.hpp"
static int bad=0; static void is(const char*n,bool ok){bad+=!ok;printf("%s %s\n",ok?"PASS":"FAIL",n);}
static bool near_(float a,float b){return std::abs(a-b)<.01f;}
int main(){
  { Hud h; h.camera_pitch=-50; h.key_down({9,9},0); h.key_down({9,9},30); h.key_up(100); is("tap switches to own height",h.own_height&&near_(h.angle,-5)&&h.dirty); h.key_down({9,9},500); h.key_up(600); is("tap again returns to original",!h.own_height); }
  { Hud h; h.camera_pitch=310; h.key_down({9,9},0); h.wheel(120); is("first wheel notch starts from current spot",near_(h.angle,-48)); h.wheel(-240); is("wheel down lowers it",near_(h.angle,-52)); h.key_up(50); is("adjusting is not a tap",h.own_height); }
  { Hud h; is("wheel zooms the game when key is up",!h.wheel(120)&&!h.own_height); }
  { Hud h; h.own_height=true; h.angle=-20; h.key_down({100,500},0); is("small bump ignored",!h.mouse({103,495})&&!h.adjusted); is("mouse up raises it, cursor put back",h.mouse({100,350})&&near_(h.angle,-10)); is("no drift when still",!h.mouse({100,500})&&near_(h.angle,-10)); }
  { Hud h; h.own_height=true; h.angle=-20; h.key_down({100,500},0); is("mouse right slides it right, height kept",h.mouse({200,500})&&near_(h.side,.3f)&&near_(h.angle,-20)); h.mouse({0,500}); is("mouse left slides it back",near_(h.side,0)); for(int i=0;i<50;i++)h.mouse({9999,500}); is("sideways limit holds",near_(h.side,2)); is("sliding is not a tap",(h.key_up(50),h.own_height.load())); h.key_down({0,0},100); h.key_up(150); is("original position is centred",near_(h.side_now(),0)); h.key_down({0,0},200); h.key_up(250); is("tap back restores the slide",near_(h.side_now(),2)); }
  { Hud h; h.own_height=true; h.key_down({0,0},0); for(int i=0;i<200;i++)h.wheel(120); bool a=near_(h.angle,60); for(int i=0;i<200;i++)h.wheel(-120); is("limits hold",a&&near_(h.angle,-80)); }
  { Hud h; h.key_down({0,0},0); h.key_up(2000); is("long hold without moving changes nothing",!h.own_height&&!h.dirty); }
  { Hud h; float p=-50; auto s=h.before(p,30,0); is("original mode never touches the camera",p==-50); Hud::after(s,p,30,0); is("  ...nor afterwards",p==-50); }
  { Hud h; h.own_height=true; h.angle=-5; float p=-50; auto s=h.before(p,30,0); is("UEVR is given the HUD angle",p==-5); float v=12,y=31; Hud::after(s,v,y,1); is("VR: head-tracked view left alone",v==12); Hud::after(s,p,30,0); is("flat screen: real camera pitch restored",p==-50); }
  { Hud h; auto s=[&](const char*w){return !strcmp(h.state(),w);}; is("state: matched at first",s("matched")); h.key_down({0,0},0); h.key_up(50); is("state: raised after a tap",s("own")); h.key_down({0,0},100); is("state: key alone changes nothing",s("own")); h.wheel(120); is("state: adjusting",s("down")); h.key_up(900); is("state: raised after adjusting",s("own")); h.key_down({0,0},1000); h.key_up(1050); is("state: tap rejoins",s("matched")); }
  printf("%s (%d failed)\n",bad?"FAILED":"ALL PASSED",bad); return bad; }
