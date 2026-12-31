#pragma once
#include <vsg/core/Value.h>
#include <vsg/ui/KeyEvent.h>
inline void ngMarkHudChord(vsg::KeyEvent& e){e.setValue("ng_hud_chord",true);e.handled=true;}
inline bool ngIsHudChord(const vsg::KeyEvent& e){bool tag=false;return e.getValue("ng_hud_chord",tag)&&tag;}
