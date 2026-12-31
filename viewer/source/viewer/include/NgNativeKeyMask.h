#pragma once
#include <cstdint>
#include <QString>
#include <QStringList>
#include <CfgReader.h>
namespace ngkeys {
constexpr uint16_t unknownMask=0x1fff;
// Plain F7..F11 bits 0..4, Alt-only F7..F11 bits 5..9; Ctrl+Shift comma/period/semicolon bits 10/11/12.
// This mask describes native bindings, not NG shortcuts.
inline uint16_t bitFor(int f,bool alt){
    return (f>=7&&f<=11)?uint16_t(1u<<(f-7+(alt?5:0))):uint16_t(0);
}
inline uint16_t binding(const QString& key,const QString& mod,bool unmodifiedButton=false){
    if(key=="KEY_Comma"||key=="KEY_Period"||key=="KEY_Semicolon"){
        const uint16_t bit=uint16_t(1u<<(key=="KEY_Comma"?10:key=="KEY_Period"?11:12));
        // Single Ctrl/Shift also match Ctrl+Shift in RRS. Unmodified
        // ButtonHandler accepts all modifiers; unmodified range/toggle does not.
        if(mod.isEmpty())return unmodifiedButton?bit:0;
        if(mod=="Ctrl"||mod=="Shift"||mod=="Ctrl+Shift"||mod=="Shift+Ctrl")return bit;
        if(mod=="Alt"||mod.contains("Alt"))return 0;
        return bit; // unrecognized modifiers: yield to native
    }
    if(!key.startsWith("KEY_F"))return 0;
    bool ok=false;const int f=key.mid(5).toInt(&ok);
    if(!ok||f<7||f>11)return 0;
    // RRS ButtonHandler explicitly accepts an unmodified button with any
    // modifier; other handlers require no modifiers for empty KeyMod.
    if(mod.isEmpty())return bitFor(f,false)|(unmodifiedButton?bitFor(f,true):0);
    if(mod=="Alt")return bitFor(f,true);
    if(mod=="Shift"||mod=="Ctrl"||mod.contains('+'))return 0;
    // Unknown modifier is not a reason to take over the native key.
    return bitFor(f,false)|bitFor(f,true);
}
inline uint16_t fromConfig(CfgReader& cfg){
    uint16_t mask=0;bool found=false;
    for(auto node=cfg.getFirstSection("Control");!node.isNull();node=cfg.getNextSection()){
        found=true;
        const auto read=[&](const char* n){QString s;cfg.getString(node,n,s);return s.trimmed();};
        const auto type=read("Type");
        const auto on=read("KeyModOnName");
        auto off=read("KeyModOffName");if(off.isEmpty())off=on;
        const bool uncertain=type!="Axis"&&type!="Switcher"&&type!="Toggle";
        mask|=binding(read("KeyName"),on,uncertain)|binding(read("KeyName"),off,uncertain);
        mask|=binding(read("KeyNameInc"),read("KeyModIncName"))|binding(read("KeyNameDec"),read("KeyModDecName"));
        mask|=binding(read("ResetKey"),read("ResetModkey"));
        for(auto pos:read("PositionKeys").split(',')){
            pos.remove(' ');pos.remove('(');pos.remove(')');
            const auto parts=pos.split(';');if(parts.size()>=2)mask|=binding(parts[0],read("PositionModkey"));
        }
    }
    return found?mask:unknownMask;
}
}
