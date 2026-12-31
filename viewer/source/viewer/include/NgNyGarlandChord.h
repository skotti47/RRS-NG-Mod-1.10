#pragma once
#include <vsg/core/Value.h>
#include <vsg/ui/KeyEvent.h>
#include <array>
namespace ngny{
inline bool isSemicolon(vsg::KeySymbol k){return k==vsg::KEY_Semicolon;}
inline void markChord(vsg::KeyEvent& e){e.setValue("ng_ny_cab_garland_chord",true);e.handled=true;}
inline bool isChord(const vsg::KeyEvent& e){bool tag=false;return isSemicolon(e.keyBase)&&e.getValue("ng_ny_cab_garland_chord",tag)&&tag;}
class Chord{
    std::array<bool,8> mods{};bool held=false,captured=false;
    static int index(vsg::KeySymbol k){
        switch(k){
        case vsg::KEY_Shift_L:return 0;case vsg::KEY_Shift_R:return 1;
        case vsg::KEY_Control_L:return 2;case vsg::KEY_Control_R:return 3;
        case vsg::KEY_Alt_L:return 4;case vsg::KEY_Alt_R:return 5;
        case vsg::KEY_Super_L:return 6;case vsg::KEY_Super_R:return 7;
        default:return -1;}
    }
public:
    void reset(){mods.fill(false);held=captured=false;}
    bool press(vsg::KeyPressEvent& e,bool available=true){
        const int m=index(e.keyBase);if(m>=0){mods[m]=true;return false;}
        if(!isSemicolon(e.keyBase))return false;
        if(held){if(captured)markChord(e);return false;}
        held=true;
        const bool shift=(e.keyModifier&vsg::MODKEY_Shift)||mods[0]||mods[1];
        const bool ctrl=(e.keyModifier&vsg::MODKEY_Control)||mods[2]||mods[3];
        const bool other=(e.keyModifier&(vsg::MODKEY_Alt|vsg::MODKEY_Meta))||mods[4]||mods[5]||mods[6]||mods[7];
        if(!shift||!ctrl||other||e.handled||!available||e.repeatCount>1)return false;
        // Do not commandeer a text field in ImGui. Captured releases
        // remain consumed after modifier release; focus events reset the chord.
        // A repeat-only event after focus loss cannot initiate an NG action.
        captured=true;markChord(e);return true;
    }
    void release(vsg::KeyReleaseEvent& e){
        const int m=index(e.keyBase);if(m>=0)mods[m]=false;
        if(!isSemicolon(e.keyBase))return;
        if(captured)markChord(e);
        if(e.repeatCount<=1){held=captured=false;}
    }
};
}
