#include <vsg/core/Inherit.h>
#include <cassert>
#include <cstdio>
#define MY_GUI_H
struct GUIParams : vsg::Inherit<vsg::Object,GUIParams>{
 bool ngTemWipersAvailable=false,ngTemWipersFront=false,ngTemWipersRear=false,ngGlassWipers=false,ngGlassWiperAvailable=false,ngTepHeatAvailable=false,ngTepHeatFront=false,ngTepHeatRear=false;
 int ngTemWiperCab=1,ngTepHeatCab=0;
};
#define VIEWER_LOGGER_H
#define LOG_INFO(...) do {std::printf(__VA_ARGS__);std::puts("");}while(0)
#include "NgWiperKeyHandler.h"
using namespace vsg;
int main(){
 auto p=GUIParams::create(); auto h=NgWiperKeyHandler::create(p);
 auto press=[&](KeySymbol k,KeyModifier m=MODKEY_OFF,unsigned rep=1,bool captured=false){KeyPressEvent e(nullptr,clock::now(),k,k,m,rep);e.handled=captured;h->apply(e);return ngIsWiperChord(e);};
 auto release=[&](KeySymbol k,KeyModifier m=MODKEY_OFF){KeyReleaseEvent e(nullptr,clock::now(),k,k,m,0);h->apply(e);return ngIsWiperChord(e);};
 p->ngGlassWiperAvailable=true;
 assert(!press(KEY_8)&&!release(KEY_8)&&!p->ngGlassWipers);
 press(KEY_Control_L);press(KEY_Shift_R);
 assert(press(KEY_8)&&p->ngGlassWipers);assert(press(KEY_8,MODKEY_OFF,3)&&p->ngGlassWipers);
 release(KEY_Control_L);release(KEY_Shift_R);assert(press(KEY_8)&&p->ngGlassWipers);assert(release(KEY_8));
 assert(!press(KEY_8)&&!release(KEY_8)&&p->ngGlassWipers);
 press(KEY_Control_R);press(KEY_Shift_L);assert(press(KEY_9)&&p->ngGlassWipers);release(KEY_9);
 press(KEY_Alt_L);assert(!press(KEY_8)&&p->ngGlassWipers);release(KEY_8);release(KEY_Alt_L);
 assert(press(KEY_8)&&!p->ngGlassWipers);release(KEY_8);
 FocusOutEvent out;h->apply(out);FocusInEvent in;h->apply(in);
 assert(!press(KEY_8)&&!release(KEY_8));
 p->ngTemWipersAvailable=true;
 auto both=static_cast<KeyModifier>(MODKEY_Control|MODKEY_Shift);
 assert(press(KEY_8,both)&&p->ngTemWipersFront&&!p->ngTemWipersRear);assert(release(KEY_8));
 assert(press(KEY_9,both)&&p->ngTemWipersRear&&p->ngTemWipersFront);release(KEY_9);
 assert(press(KEY_8,both)&&!p->ngTemWipersFront&&p->ngTemWipersRear);release(KEY_8);
 assert(press(KEY_9,both)&&!p->ngTemWipersRear&&!p->ngTemWipersFront);release(KEY_9);
 assert(press(KEY_8,both,1,true)&&p->ngTemWipersFront);release(KEY_8);assert(press(KEY_8,both)&&!p->ngTemWipersFront);release(KEY_8);
 press(KEY_8);press(KEY_Control_L);press(KEY_Shift_L);assert(!press(KEY_8,both)&&!p->ngTemWipersFront);release(KEY_8);release(KEY_Control_L);release(KEY_Shift_L);
 press(KEY_F13);release(KEY_F13);assert(p->ngTemWipersRear);press(KEY_F14);release(KEY_F14);assert(p->ngTemWipersFront);press(KEY_F15);release(KEY_F15);assert(!p->ngTemWipersRear);
 p->ngTepHeatAvailable=true;press(KEY_F16);release(KEY_F16);assert(p->ngTepHeatFront);
 std::puts("PASS: actual handler, generic, TEM15 front/rear independent, legacy F13-16, modifier order, repeat, focus, plain, Alt, reserved chord despite GUI capture");
}

