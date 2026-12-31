#pragma once
#include <vsg/core/Inherit.h>
#include <vsg/core/Visitor.h>
#include <vsg/ui/KeyEvent.h>
#include <vsg/ui/WindowEvent.h>
#include <array>
#include <functional>
#include "MyGui.h"
#include "StationsHandler.h"
#include "TrainLabelsHandler.h"
#include "tcp-client.h"
#include "VehiclesHandler.h"
#include "VehicleExterior.h"
#include "UpdateViewerHandler.h"
#include "Logger.h"
#include "NgHudChord.h"
#include "NgWiperChord.h"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
// Hotkeys are handled on native key events, not by GUI-frame polling.
class NgHudKeyHandler final : public vsg::Inherit<vsg::Visitor,NgHudKeyHandler> {
    vsg::ref_ptr<GUIParams> params;
    std::array<bool,5> held{},captured{};
    std::array<bool,8> mods{};
    std::function<bool(vsg::KeySymbol,bool)> nativePriority;
    static int modIndex(vsg::KeySymbol k){switch(k){case vsg::KEY_Shift_L:return 0;case vsg::KEY_Shift_R:return 1;case vsg::KEY_Control_L:return 2;case vsg::KEY_Control_R:return 3;case vsg::KEY_Alt_L:return 4;case vsg::KEY_Alt_R:return 5;case vsg::KEY_Super_L:return 6;case vsg::KEY_Super_R:return 7;default:return -1;}}
    static int keyIndex(vsg::KeySymbol k){return k>=vsg::KEY_F7&&k<=vsg::KEY_F11?int(k-vsg::KEY_F7):-1;}
public:
    explicit NgHudKeyHandler(vsg::ref_ptr<GUIParams> p,std::function<bool(vsg::KeySymbol,bool)> priority={}):params(std::move(p)),nativePriority(std::move(priority)){}
    void apply(vsg::FocusOutEvent&) override{held.fill(false);captured.fill(false);mods.fill(false);}
    void apply(vsg::FocusInEvent&) override{held.fill(false);captured.fill(false);mods.fill(false);}
    void apply(vsg::KeyReleaseEvent& e) override{const int m=modIndex(e.keyBase);if(m>=0)mods[m]=false;const int k=keyIndex(e.keyBase);if(k>=0){if(captured[k])ngMarkHudChord(e);if(e.repeatCount<=1){held[k]=false;captured[k]=false;}}}
    void apply(vsg::KeyPressEvent& e) override{
        const int m=modIndex(e.keyBase);if(m>=0){mods[m]=true;return;}
        const int k=keyIndex(e.keyBase);if(k<0)return;
        if(held[k]){if(captured[k])ngMarkHudChord(e);return;}held[k]=true;
        if(!params||ngIsWiperChord(e)||e.handled||e.repeatCount>1)return;
        bool hshift=(e.keyModifier&vsg::MODKEY_Shift)||mods[0]||mods[1];
        bool hctrl=(e.keyModifier&vsg::MODKEY_Control)||mods[2]||mods[3];
        bool alt=(e.keyModifier&vsg::MODKEY_Alt)||mods[4]||mods[5];
        bool meta=(e.keyModifier&vsg::MODKEY_Meta)||mods[6]||mods[7];
#ifdef _WIN32
        // The current foreground window's actual modifier keys override stale
        // ImGui/keyboard state after Alt-Tab or intercepted macro key releases.
        DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        if(pid==GetCurrentProcessId()){
            auto down=[](int vk){return (GetAsyncKeyState(vk)&0x8000)!=0;};
            hshift=down(VK_SHIFT);hctrl=down(VK_CONTROL);alt=down(VK_MENU);meta=down(VK_LWIN)||down(VK_RWIN);
        }
#endif
        const bool plain=!hctrl&&!hshift&&!alt&&!meta, altOnly=alt&&!hctrl&&!hshift&&!meta;
        // Modified F7-F11 with Shift/Ctrl are native pneumatic control keys.
        // Never capture them, including their releases. F10 and Alt+F10 open the same native settings.
        if(!plain&&!(altOnly&&k==3))return;
        if(nativePriority&&nativePriority(e.keyBase,altOnly))return;
        captured[k]=true;ngMarkHudChord(e);
        auto& p=*params;
        switch(k){
        case 0:if(plain){p.ngHudMasterVisible=!p.ngHudMasterVisible;
            if(p.ngHudMasterVisible&&!p.hud_show_profile&&!p.hud_show_timetable&&!p.hud_show_trains_list&&!p.hud_show_weather)
                p.hud_show_profile=true;
            if(p.stations_handler)p.stations_handler->setVisible(p.ngHudMasterVisible&&p.hud_show_stations);
            if(p.train_labels_handler)p.train_labels_handler->setVisible(p.ngHudMasterVisible&&p.hud_show_train_labels);
        }break;
        case 1:if(plain)p.is_show_trane_rename_dialog=!p.is_show_trane_rename_dialog;break;
        case 2:if(plain&&p.viewer_handler&&p.vehicles_handler&&p.vehicles_handler->getCurrentVehicle()){p.is_show_debug_msg=!p.is_show_debug_msg;p.viewer_handler->setDebugMsgRequestNeeded(p.is_show_debug_msg);}break;
        case 3:if(plain||altOnly)p.is_show_settings=!p.is_show_settings;break;
        case 4:if(plain)p.is_show_statistics=!p.is_show_statistics;break;
        }
        LOG_INFO("NG HUD key F%d mods shift=%d ctrl=%d other=%d panel=%d%d%d%d stats=%d full=%d",k+7,int(hshift),int(hctrl),int(alt||meta),int(p.hud_show_profile),int(p.hud_show_timetable),int(p.hud_show_trains_list),int(p.hud_show_weather),int(p.is_show_statistics),int(p.hud_timetable_full));
    }
};