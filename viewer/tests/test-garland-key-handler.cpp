#include <vsg/core/Inherit.h>
#include <cassert>
#include <cstdio>
#define VIEWER_LOGGER_H
#define LOG_INFO(...) do {}while(0)
#include "NgNyGarlandKeyHandler.h"
using namespace vsg;
int main(){
 bool blocked=false;
 auto h=NgNyGarlandKeyHandler::create([&](KeySymbol key,bool){return blocked&&key==KEY_Semicolon;});
 const auto cs=static_cast<KeyModifier>(MODKEY_Control|MODKEY_Shift);
 const auto csa=static_cast<KeyModifier>(MODKEY_Control|MODKEY_Shift|MODKEY_Alt);
 auto press=[&](KeySymbol k,KeyModifier m=MODKEY_OFF,unsigned rep=1,bool captured=false){KeyPressEvent e(nullptr,clock::now(),k,k,m,rep);e.handled=captured;h->apply(e);return ngny::isChord(e);};
 auto release=[&](KeySymbol k){KeyReleaseEvent e(nullptr,clock::now(),k,k,MODKEY_OFF,0);h->apply(e);return ngny::isChord(e);};
 ngny::setMode(ngny::Mode::steady);
 for(auto k:{KEY_g,KEY_G,KEY_Quote,KEY_Comma,KEY_Period,KEY_F10})for(auto m:{MODKEY_OFF,MODKEY_Control,MODKEY_Shift,MODKEY_Alt,cs,csa}){assert(!press(k,m));assert(!release(k));assert(ngny::mode()==ngny::Mode::steady);}
 for(auto m:{MODKEY_OFF,MODKEY_Control,MODKEY_Shift,MODKEY_Alt,csa}){assert(!press(KEY_Semicolon,m));assert(!release(KEY_Semicolon));assert(ngny::mode()==ngny::Mode::steady);}
 assert(!press(KEY_Semicolon,cs,1,true));assert(!release(KEY_Semicolon));assert(ngny::mode()==ngny::Mode::steady);
 blocked=true;assert(!press(KEY_Semicolon,cs));assert(!release(KEY_Semicolon));assert(ngny::mode()==ngny::Mode::steady);blocked=false;
 assert(press(KEY_Semicolon,cs));assert(ngny::mode()==ngny::Mode::breath);assert(press(KEY_Semicolon,cs,4));assert(ngny::mode()==ngny::Mode::breath);assert(release(KEY_Semicolon));
 press(KEY_Control_L);press(KEY_Shift_R);assert(press(KEY_Semicolon));assert(ngny::mode()==ngny::Mode::alternating);release(KEY_Control_L);release(KEY_Shift_R);assert(release(KEY_Semicolon));
 assert(press(KEY_Semicolon,cs));assert(ngny::mode()==ngny::Mode::wave);FocusOutEvent out;h->apply(out);FocusInEvent in;h->apply(in);assert(!release(KEY_Semicolon));
 assert(press(KEY_Semicolon,cs));assert(release(KEY_Semicolon));assert(ngny::mode()==ngny::Mode::slowBlink);
 assert(press(KEY_Semicolon,cs));assert(release(KEY_Semicolon));assert(ngny::mode()==ngny::Mode::off);
 assert(press(KEY_Semicolon,cs));assert(release(KEY_Semicolon));assert(ngny::mode()==ngny::Mode::steady);
 assert(!press(KEY_Semicolon,cs,3));assert(ngny::mode()==ngny::Mode::steady);assert(!release(KEY_Semicolon));
 puts("PASS: Ctrl+Shift+semicolon cycles all 6 native garland modes, plain punctuation/old G unchanged, GUI/priority/focus/repeat/release guarded");
}
