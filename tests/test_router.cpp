#define NOMINMAX
#include <algorithm>
#include <cstdio>
#include <string>
#include "router.hpp"
static std::string out; static int bad = 0; static Router r; static uint64_t t = 1000; static POINT p{500,500};
static const char* nm(UINT m){switch(m){case WM_RBUTTONDOWN:return"R+ ";case WM_RBUTTONUP:return"R- ";case WM_RBUTTONDBLCLK:return"RR ";case WM_LBUTTONDOWN:return"L+ ";case WM_LBUTTONUP:return"L- ";case WM_LBUTTONDBLCLK:return"LL ";case WM_MBUTTONDOWN:return"M+ ";case WM_MBUTTONUP:return"M- ";}return"? ";}
static void msg(UINT m){ if(r.on_message(m,0,0,p,t)) out+=nm(m); }
static void run(int ms){ for(int i=0;i<ms;i+=5){t+=5; r.update(p,t);} }
static void fresh(){ r=Router{}; r.can_rotate=r.can_pan=true; p={500,500}; t+=5000; out.clear();
  r.post=[](UINT m,WPARAM w,LPARAM l){ if(!r.on_message(m,w,l,p,t)) out+="LOOP "; else out+=nm(m);} ; }
static void is(const char* n,const std::string& want){ bool ok=out==want; bad+=!ok; printf("%s %-46s [%s]%s\n",ok?"PASS":"FAIL",n,out.c_str(),ok?"":(" wanted ["+want+"]").c_str()); }
int main(){
  fresh(); msg(WM_RBUTTONDOWN); run(80); msg(WM_RBUTTONUP); run(60); is("right click = move order","R+ R- ");
  fresh(); msg(WM_RBUTTONDOWN); run(60); msg(WM_RBUTTONUP); run(20); msg(WM_RBUTTONDBLCLK); run(60); msg(WM_RBUTTONUP); run(60); is("fast double right click = run order","R+ R- RR R- ");
  fresh(); msg(WM_RBUTTONDOWN); p.x+=5; run(80); msg(WM_RBUTTONUP); run(60); is("shaky right click is still a click","R+ R- ");
  fresh(); msg(WM_RBUTTONDOWN); run(30); p.x+=15; run(20); msg(WM_RBUTTONUP); run(60); is("quick click with small slip is a click","R+ R- ");
  fresh(); msg(WM_RBUTTONDOWN); run(130); p.x+=30; run(300); msg(WM_RBUTTONUP); run(60); is("right hold + move = rotate, no move order","M+ M- ");
  fresh(); msg(WM_RBUTTONDOWN); p.x+=90; run(5); msg(WM_RBUTTONUP); run(60); is("fast right flick = rotate","M+ M- ");
  fresh(); msg(WM_RBUTTONDOWN); run(900); msg(WM_RBUTTONUP); run(60); is("long still right press = move order","R+ R- ");
  fresh(); msg(WM_MBUTTONDOWN); p.x+=90; run(300); msg(WM_MBUTTONUP); is("middle drag = set squad facing","R+ R- ");
  fresh(); msg(WM_LBUTTONDOWN); run(80); msg(WM_LBUTTONUP); run(60); is("left click = interact","L+ L- ");
  fresh(); msg(WM_LBUTTONDOWN); run(700); msg(WM_LBUTTONUP); run(60); is("left hold still = hold to interact","L+ L- ");
  fresh(); msg(WM_LBUTTONDOWN); run(230); is("  ...and it starts while held","L+ ");
  fresh(); msg(WM_LBUTTONDOWN); run(130); p.x+=20; p.y-=10; run(5); int dx=0,dy=0; bool g=r.take_pan(p,dx,dy); p.x+=7; int d2=0,e2=0; r.take_pan(p,d2,e2); msg(WM_LBUTTONUP); run(60); out+= (g&&dx==20&&dy==-10&&d2==7&&e2==0)?"pan":"BADPAN"; is("left drag = pan, no click sent","pan");
  fresh(); r.can_pan=false; msg(WM_LBUTTONDOWN); p.x+=90; run(300); msg(WM_LBUTTONUP); is("left drag over UI/skill untouched","L+ L- ");
  fresh(); r.can_rotate=r.can_pan=false; msg(WM_RBUTTONDOWN); p.x+=90; run(300); msg(WM_RBUTTONUP); msg(WM_MBUTTONDOWN); msg(WM_MBUTTONUP); is("menus: all buttons untouched","R+ R- M+ M- ");
  fresh(); msg(WM_RBUTTONDOWN); p.x+=90; run(5); r.can_rotate=false; msg(WM_RBUTTONUP); is("menu opens mid-rotate: button released","M+ M- ");
  fresh(); msg(WM_RBUTTONDOWN); p.x+=90; run(5); msg(WM_KILLFOCUS); out.erase(out.find("? "),2); msg(WM_RBUTTONDOWN); run(50); msg(WM_RBUTTONUP); run(50); is("alt-tab mid-rotate recovers","M+ M- R+ R- ");
  fresh(); msg(WM_RBUTTONDOWN); p.x+=90; run(5); for(int i=0;i<50;i++){t+=5; r.check_lost(r.right,WM_RBUTTONUP,false,t);} is("lost release cannot stick","M+ M- ");
  fresh(); msg(WM_RBUTTONDOWN); p.x+=90; run(5); msg(WM_LBUTTONDOWN); run(60); msg(WM_LBUTTONUP); run(60); msg(WM_RBUTTONUP); is("left click while rotating","M+ L+ L- M- ");
  fresh(); r.can_click=false; msg(WM_RBUTTONDOWN); run(60); msg(WM_RBUTTONUP); msg(WM_LBUTTONDOWN); run(600); msg(WM_LBUTTONUP); msg(WM_MBUTTONDOWN); msg(WM_MBUTTONUP); run(60); is("nothing under the crosshair: no clicks at all","");
  fresh(); r.can_click=false; msg(WM_RBUTTONDOWN); run(130); p.x+=30; run(300); msg(WM_RBUTTONUP); is("  ...but rotating still works","M+ M- ");
  fresh(); r.can_click=false; r.can_pan=false; msg(WM_LBUTTONDOWN); run(60); msg(WM_LBUTTONUP); run(60); is("  ...and covered spots ignore a left click","");
  printf("%s (%d failed)\n",bad?"FAILED":"ALL PASSED",bad); return bad;
}
