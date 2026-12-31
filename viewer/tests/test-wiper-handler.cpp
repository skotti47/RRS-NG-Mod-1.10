#include <vsg/core/Inherit.h>
#include <cassert>
#include <cstdio>
#define MY_GUI_H
struct GUIParams : vsg::Inherit<vsg::Object,GUIParams>{
 bool ngTemWipersAvailable=false,ngTemWipersFront=false,ngTemWipersRear=false,ngGlassWipers=false,ngGlassWiperAvailable=false;
 int ngTemWiperCab=1;
};
#define VIEWER_LOGGER_H
#define LOG_INFO(...) do {}while(0)
#include "NgWiperKeyHandler.h"
using namespace vsg;
int main(){
 auto p=GUIParams::create();auto h=NgWiperKeyHandler::create(p);
 auto cs=static_cast<KeyModifier>(MODKEY_Control|MODKEY_Shift);
 auto press=[&](KeySymbol k,KeyModifier m=MODKEY_OFF,unsigned rep=1,bool captured=false){KeyPressEvent e(nullptr,clock::now(),k,k,m,rep);e.handled=captured;h->apply(e);return ngIsWiperChord(e);};
 auto release=[&](KeySymbol k){KeyReleaseEvent e(nullptr,clock::now(),k,k,MODKEY_OFF,0);h->apply(e);return ngIsWiperChord(e);};
 p->ngGlassWiperAvailable=true;
 for(auto k : {KEY_8,KEY_9,KEY_g,KEY_G,KEY_F7,KEY_F8,KEY_F9,KEY_F10,KEY_F11})
  for(auto m : {MODKEY_OFF,MODKEY_Control,MODKEY_Shift,MODKEY_Alt,cs}){assert(!press(k,m));assert(!release(k));assert(!p->ngGlassWipers);}
 for(auto k:{KEY_Comma,KEY_Period})
  for(auto m:{MODKEY_OFF,MODKEY_Control,MODKEY_Shift,MODKEY_Alt}){assert(!press(k,m));assert(!release(k));}
 assert(!press(KEY_Period,cs)&&!release(KEY_Period));
 assert(press(KEY_Comma,cs)&&p->ngGlassWipers);assert(press(KEY_Comma,cs,3)&&p->ngGlassWipers);assert(release(KEY_Comma));
 assert(!press(KEY_Comma,cs,1,true)&&p->ngGlassWipers);assert(!release(KEY_Comma));
 press(KEY_Control_L);press(KEY_Shift_R);assert(press(KEY_Comma)&&!p->ngGlassWipers);release(KEY_Control_L);release(KEY_Shift_R);assert(release(KEY_Comma));
 FocusOutEvent out;h->apply(out);FocusInEvent in;h->apply(in);
 p->ngGlassWiperAvailable=false;assert(!press(KEY_Comma,cs)&&!release(KEY_Comma));
 p->ngTemWipersAvailable=true;
 assert(press(KEY_Comma,cs)&&p->ngTemWipersFront&&!p->ngTemWipersRear);assert(release(KEY_Comma));
 assert(press(KEY_Period,cs)&&p->ngTemWipersFront&&p->ngTemWipersRear);assert(release(KEY_Period));
 assert(press(KEY_Comma,cs)&&!p->ngTemWipersFront&&p->ngTemWipersRear);assert(release(KEY_Comma));
 assert(press(KEY_Period,cs)&&!p->ngTemWipersRear);assert(release(KEY_Period));
 press(KEY_F13);release(KEY_F13);assert(p->ngTemWipersRear);press(KEY_F14);release(KEY_F14);assert(p->ngTemWipersFront);
 auto q=GUIParams::create();int toggled=0;bool available=true,blocked=false;
 auto n=NgWiperKeyHandler::create(q,[&](KeySymbol k,bool){return blocked&&k==KEY_Comma;},[&](bool trigger){if(!available)return false;if(trigger)++toggled;return true;});
 auto np=[&](KeySymbol k,unsigned rep=1){KeyPressEvent e(nullptr,clock::now(),k,k,cs,rep);n->apply(e);return ngIsWiperChord(e);};
 auto nr=[&](KeySymbol k){KeyReleaseEvent e(nullptr,clock::now(),k,k,MODKEY_OFF,0);n->apply(e);return ngIsWiperChord(e);};
 assert(np(KEY_Comma)&&toggled==1&&!q->ngGlassWipers);assert(np(KEY_Comma,4)&&toggled==1);assert(nr(KEY_Comma));
 blocked=true;assert(!np(KEY_Comma)&&toggled==1);assert(!nr(KEY_Comma));blocked=false;
 available=false;assert(!np(KEY_Comma)&&toggled==1);assert(!nr(KEY_Comma));available=true;
 assert(!np(KEY_Period)&&toggled==1);assert(!nr(KEY_Period));assert(np(KEY_Comma)&&toggled==2);assert(nr(KEY_Comma));
 puts("PASS: Ctrl+Shift+comma/period, all stock F7-F11 and old G/digits unaffected, plain punctuation unaffected, independent TEM and native TEP callback, repeats/release, GUI and custom priority");
}
