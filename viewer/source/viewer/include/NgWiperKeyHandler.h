#pragma once
#include <vsg/core/Inherit.h>
#include <vsg/core/Visitor.h>
#include <vsg/ui/KeyEvent.h>
#include <vsg/ui/WindowEvent.h>
#include <array>
#include <functional>
#include "MyGui.h"
#include "Logger.h"
#include "NgWiperChord.h"
class NgWiperKeyHandler final : public vsg::Inherit<vsg::Visitor,NgWiperKeyHandler> {
    vsg::ref_ptr<GUIParams> params;
    std::array<bool,4> held{};
    NgWiperChord chord;
    std::function<bool(vsg::KeySymbol,bool)> nativePriority;
    std::function<bool(bool)> nativeWiper; // query with false, toggle with true
    static int command(vsg::KeySymbol k){return k==vsg::KEY_F13?0:k==vsg::KEY_F14?1:k==vsg::KEY_F15?2:k==vsg::KEY_F16?3:-1;}
public:
    explicit NgWiperKeyHandler(vsg::ref_ptr<GUIParams> p,std::function<bool(vsg::KeySymbol,bool)> priority={},std::function<bool(bool)> wiper={}):params(std::move(p)),nativePriority(std::move(priority)),nativeWiper(std::move(wiper)){}
    void apply(vsg::KeyPressEvent& e) override {
        const bool freeKey=!nativePriority||!nativePriority(e.keyBase,true);
        const bool nativeAvailable=(e.keyBase==vsg::KEY_Comma||e.keyBase==vsg::KEY_F13)&&freeKey&&nativeWiper&&nativeWiper(false);
        const int bank=chord.press(e,freeKey&&params&&(nativeAvailable||params->ngGlassWiperAvailable||params->ngTemWipersAvailable),freeKey&&params&&params->ngTemWipersAvailable);
        if(bank>=0&&params){
            LOG_INFO("NG wiper shortcut Ctrl+Shift+%s, generic=%d TEM15=%d",bank==0?",":".",int(params->ngGlassWiperAvailable),int(params->ngTemWipersAvailable));
            if(bank==0&&nativeAvailable){nativeWiper(true);}
            else if(params->ngTemWipersAvailable){
                auto& enabled=bank==0?params->ngTemWipersFront:params->ngTemWipersRear;
                enabled=!enabled;LOG_INFO("NG TEM15 %s wipers hotkey: %s",bank==0?"front":"rear",enabled?"on":"off");
            }else if(bank==0&&params->ngGlassWiperAvailable){
                params->ngGlassWipers=!params->ngGlassWipers;
                LOG_INFO("NG wipers hotkey: %s",params->ngGlassWipers?"on":"off");
            }
        }
        const int idx=command(e.keyBase);if(idx<0||idx==3)return;
        if(!held[idx]&&params&&!e.handled){
            if(idx==0&&nativeAvailable){nativeWiper(true);}
            else if(params->ngTemWipersAvailable){
                const int bank=idx==0?params->ngTemWiperCab:(idx-1);
                auto& enabled=bank==0?params->ngTemWipersFront:params->ngTemWipersRear;
                enabled=!enabled;LOG_INFO("NG TEM15 %s wipers hotkey: %s",bank==0?"front":"rear",enabled?"on":"off");
            }else if(idx==0&&params->ngGlassWiperAvailable){
                params->ngGlassWipers=!params->ngGlassWipers;
                LOG_INFO("NG wipers hotkey: %s",params->ngGlassWipers?"on":"off");
            }
        }
        held[idx]=true;e.handled=true;
    }
    void apply(vsg::KeyReleaseEvent& e) override {chord.release(e);const int idx=command(e.keyBase);if(idx>=0&&idx!=3){held[idx]=false;e.handled=true;}}
    void apply(vsg::FocusOutEvent&) override {held.fill(false);chord.reset();}
    void apply(vsg::FocusInEvent&) override {held.fill(false);chord.reset();}
};



