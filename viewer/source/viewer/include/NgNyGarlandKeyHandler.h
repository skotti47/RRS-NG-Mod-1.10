#pragma once
#include "NgNyCabGarland.h"
#include "NgNyGarlandChord.h"
#include "Logger.h"
#include <vsg/ui/WindowEvent.h>
#include <functional>
#include <utility>
class NgNyGarlandKeyHandler final:public vsg::Inherit<vsg::Visitor,NgNyGarlandKeyHandler>{
    ngny::Chord chord;
    std::function<bool(vsg::KeySymbol,bool)> nativePriority;
public:
    explicit NgNyGarlandKeyHandler(std::function<bool(vsg::KeySymbol,bool)> priority={}):nativePriority(std::move(priority)){}
    void apply(vsg::KeyPressEvent& e)override{
        const bool freeKey=!nativePriority||!nativePriority(e.keyBase,false);
        if(chord.press(e,freeKey)){
            auto m=ngny::cycle();
            LOG_INFO("NG NY cab garlands mode: %s (Ctrl+Shift+Semicolon)",ngny::modeName(m));
        }
    }
    void apply(vsg::KeyReleaseEvent& e)override{chord.release(e);}
    void apply(vsg::FocusInEvent&)override{chord.reset();}
    void apply(vsg::FocusOutEvent&)override{chord.reset();}
};
