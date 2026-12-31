#include <vsg/core/Inherit.h>
#include <cassert>
#include <cstdio>
#define MY_GUI_H
#define STATIONS_HANDLER_H
#define TRAIN_LABELS_HANDLER_H
#define VEHICLES_HANDLER_H
#define VEHICLE_EXTERIOR_H
#define UPDATE_VIEWER_HANDLER_H
#define TCP_CLIENT_H
#define VIEWER_LOGGER_H
#define LOG_INFO(...) do {}while(0)
struct StationsHandler {bool visible=false;void setVisible(bool b){visible=b;}};
struct TrainLabelsHandler {bool visible=false;void setVisible(bool b){visible=b;}};
struct VehiclesHandler {int x=1;int* getCurrentVehicle(){return &x;}};
struct UpdateViewerHandler {bool debug=false;void setDebugMsgRequestNeeded(bool b){debug=b;}};
struct GUIParams : vsg::Inherit<vsg::Object,GUIParams>{
 StationsHandler* stations_handler=nullptr;TrainLabelsHandler* train_labels_handler=nullptr;
 VehiclesHandler* vehicles_handler=nullptr;UpdateViewerHandler* viewer_handler=nullptr;
 bool ngHudMasterVisible=false,hud_show_profile=false,hud_show_stations=false,hud_show_train_labels=false;
 bool hud_show_timetable=false,hud_timetable_full=false,hud_show_trains_list=false,hud_show_weather=false;
 bool is_show_settings=false,is_show_statistics=false,is_show_trane_rename_dialog=false,is_show_debug_msg=false;
};
#include "NgHudKeyHandler.h"
using namespace vsg;
int main(){
 auto p=GUIParams::create();VehiclesHandler vs;UpdateViewerHandler viewer;p->vehicles_handler=&vs;p->viewer_handler=&viewer;
 auto h=NgHudKeyHandler::create(p);
 auto press=[&](KeySymbol k,KeyModifier m=MODKEY_OFF,unsigned rep=1,bool captured=false){KeyPressEvent e(nullptr,clock::now(),k,k,m,rep);e.handled=captured;h->apply(e);return ngIsHudChord(e);};
 auto release=[&](KeySymbol k){KeyReleaseEvent e(nullptr,clock::now(),k,k,MODKEY_OFF,0);h->apply(e);return ngIsHudChord(e);};
 auto cs=static_cast<KeyModifier>(MODKEY_Control|MODKEY_Shift);
 for(auto k:{KEY_F7,KEY_F8,KEY_F9,KEY_F10,KEY_F11})
   for(auto m:{MODKEY_Control,MODKEY_Shift,cs}){assert(!press(k,m));assert(!release(k));}
 for(auto k:{KEY_F7,KEY_F8,KEY_F9,KEY_F11}) {assert(!press(k,MODKEY_Alt));assert(!release(k));}
 assert(press(KEY_F7)&&p->ngHudMasterVisible&&p->hud_show_profile);assert(press(KEY_F7,MODKEY_OFF,4));assert(release(KEY_F7));assert(press(KEY_F7)&&!p->ngHudMasterVisible);assert(release(KEY_F7));
 assert(press(KEY_F8)&&p->is_show_trane_rename_dialog);assert(release(KEY_F8));
 assert(press(KEY_F9)&&p->is_show_debug_msg&&viewer.debug);assert(release(KEY_F9));
 assert(press(KEY_F10)&&p->is_show_settings);assert(release(KEY_F10));assert(press(KEY_F10,MODKEY_Alt)&&!p->is_show_settings);assert(release(KEY_F10));
 assert(press(KEY_F11)&&p->is_show_statistics);assert(release(KEY_F11));
 assert(!press(KEY_Comma,cs)&&!release(KEY_Comma));assert(!press(KEY_Period,cs)&&!release(KEY_Period));
 assert(!press(KEY_F10,MODKEY_OFF,1,true));assert(!release(KEY_F10));
 auto q=GUIParams::create();auto guarded=NgHudKeyHandler::create(q,[](KeySymbol k,bool alt){return k==KEY_F10&&alt;});
 KeyPressEvent e(nullptr,clock::now(),KEY_F10,KEY_F10,MODKEY_Alt,1);guarded->apply(e);assert(!ngIsHudChord(e)&&!q->is_show_settings);
 puts("PASS: F7 HUD master, F8 rename, F9 debug, F10/Alt+F10 same settings, F11 statistics; Shift/Ctrl pneumatic commands and new wiper chords unaffected");
}
