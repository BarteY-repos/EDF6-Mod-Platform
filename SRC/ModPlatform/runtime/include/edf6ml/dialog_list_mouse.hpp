#pragma once
#include <algorithm>
#include <array>
#include "edf6ml/dialog_list_limit.hpp"

// Mouse and scroll bar for a list that dialog_list_limit.hpp made scrollable.
//
// The game's hit test (968220) knows scrolling lists, but it compares the cursor
// with the list's position as if that were a screen position. That holds for the
// mission list, which lies directly on the screen; in a dialog the list lies in a
// window, so every row was refused. Dialogs also have no wheel or drag handling,
// and without a bar of its own a list gets ui::ScrollBar_Test, the developers'
// blue and yellow test bar. A limited list therefore carries the bar below, drawn
// like the mission list's (ScrollBar_Base / ScrollBar_Knob); it also marks the
// lists these functions may touch.
namespace edf6ml::dialoglist {

// Inside 968220: the parent scrolls, is the cursor in its visible part?
constexpr std::uintptr_t kRowHookRva=0x9683E2;
constexpr std::uintptr_t kRowNativeRva=0x9683F4;    // the game's own test
constexpr std::uintptr_t kRowNoScrollRva=0x96853D;  // the parent does not scroll
constexpr std::uintptr_t kRowVisibleRva=0x96852D;   // add the scroll offset, test the row
constexpr std::uintptr_t kRowHiddenRva=0x968452;    // not hit
// Inside 7F0480: the mouse gives focus to a row (two places).
constexpr std::uintptr_t kFocusHookARva=0x7F06E2;
constexpr std::uintptr_t kFocusReturnARva=0x7F08B4;
constexpr std::uintptr_t kFocusHookBRva=0x7F07E3;
constexpr std::uintptr_t kFocusReturnBRva=0x7F080B;
// Inside 83FA70, the update of a vertical list, before its mouse and key checks.
constexpr std::uintptr_t kUpdateHookRva=0x83FACF;
constexpr std::uintptr_t kUpdateReturnRva=0x83FADD;

constexpr std::array<std::uint8_t,18> kRowPrologue={0x48,0x8b,0x45,0x00,0x48,0x83,0xb8,0xc0,0x00,0x00,0x00,0x00,0x0f,0x84,0x49,0x01,0x00,0x00};
constexpr std::array<std::uint8_t,18> kFocusAPrologue={0xb2,0x01,0x48,0x8b,0xcb,0xe8,0x74,0xac,0xff,0xff,0x40,0xb7,0x01,0xe9,0xc0,0x01,0x00,0x00};
constexpr std::array<std::uint8_t,16> kFocusBPrologue={0xb2,0x01,0x48,0x8b,0x4d,0xd0,0xe8,0x72,0xab,0xff,0xff,0x40,0xb7,0x01,0xeb,0x18};
constexpr std::array<std::uint8_t,14> kUpdatePrologue={0x48,0x8b,0x06,0x8b,0x48,0x10,0xff,0xc1,0xf7,0xc1,0xfe,0xff,0xff,0xff};
inline bool MouseSitesNative(const std::uint8_t* edf) noexcept {
    const auto same=[&](std::uintptr_t rva,const auto& bytes){return std::memcmp(edf+rva,bytes.data(),bytes.size())==0;};
    return same(kRowHookRva,kRowPrologue)&&same(kFocusHookARva,kFocusAPrologue)&&same(kFocusHookBRva,kFocusBPrologue)&&same(kUpdateHookRva,kUpdatePrologue);
}

constexpr std::uintptr_t kSetScrollBarRva=0x84D540;  // Layout::SetScrollBar(shared_ptr), consumes it
constexpr std::uintptr_t kFocusRva=0x7EB360;         // Component::Focus(this,true)
constexpr std::uintptr_t kDrawRectRva=0x1155D50;
constexpr std::uintptr_t kDrawDeviceRva=0x2139A78;
constexpr std::uintptr_t kIdentityRva=0x1FFF3D0;
constexpr std::uintptr_t kCursorRva=0x20B28B0;

constexpr std::size_t kElementScrollY=0xC0;         // {current 0..1, target 0..1, content height, smooth}
constexpr std::size_t kElementScrollBar=0xD0;
constexpr std::size_t kElementUserScrolled=0xE0;    // set: do not follow the focused row; keys clear it
constexpr std::size_t kElementParent=0x128;
constexpr std::size_t kElementX=0x1A0;
constexpr std::size_t kElementY=0x1A4;
constexpr std::size_t kElementWidth=0x1B8;
constexpr std::size_t kElementAnchor=0x1F0;
constexpr std::size_t kElementOffsetY=0x214;
constexpr std::size_t kInputMouseHeld=0x2D0;
constexpr std::size_t kInputMousePressed=0x2D1;
constexpr std::size_t kInputWheel=0xDD0;            // notches, positive = up
constexpr std::size_t kInputEatClick=0x4559;
constexpr std::size_t kCursorX=0x10;
constexpr std::size_t kCursorY=0x14;
constexpr std::size_t kCursorSkipHover=0x50;        // one frame without hover selection

constexpr float kBarWidth=11.0f;                    // ScrollBarBase in lyt_HUiHQMissionSelect
constexpr float kBarGap=11.0f;                      // the free margin right of the rows is 32
constexpr float kMinKnob=50.0f;
constexpr float kBarReach=7.0f;                     // a little easier to grab than 11 pixels
constexpr float kWheelStep=3.0f*kRowStep;           // the mission list moves about as far per notch

// A ui::ScrollBar plus its shared_ptr control block. One static object serves
// every list; its count starts high, so the game never destroys it.
struct Bar {
    const void* const* vtable;                      // {destructor, draw}
    const void* const* ctrlVtable;                  // control block: {dispose, delete}
    volatile std::int32_t uses=0x40000000,weaks=0x40000000;
    std::uintptr_t edf=0;
    float left=0,top=0;                             // the rows' corner inside the list element
    const void* dragged=nullptr; float grab=0;      // scroll state being dragged; grip inside the knob
};

inline float KnobHeight(float view,float content) noexcept {
    if(!(content>view)||view<=0)return view;
    return std::min(view,std::max(kMinKnob,view*view/content));
}
inline float Clamp01(float v) noexcept {return v>0?(v<1?v:1.0f):0.0f;}

inline bool IsOurs(const Bar& bar,const void* element) noexcept {return element&&Read<const void*>(element,kElementScrollBar)==&bar;}

// group: a list Limit() returned true for.
inline void Attach(Bar& bar,std::uintptr_t edf,void* group) noexcept {
    const auto* skin=Read<const std::uint8_t*>(group,kElementSkin);
    bar.edf=edf;bar.left=skin?Read<float>(skin,kSkinMargins):0;bar.top=skin?Read<float>(skin,kSkinMargins+4):0;
    bar.dragged=nullptr;
    void* ref[2]={&bar,&bar.ctrlVtable};
    reinterpret_cast<void(__fastcall*)(void*,void**)>(edf+kSetScrollBarRva)(group,ref);
}

// ui::ScrollBar::Draw(direction, context, scroll state, rectangle). The context's
// matrix puts (0,0) at the list element's corner; the rectangle has the margins
// taken off its size only.
inline void __fastcall Draw(Bar* bar,std::int32_t direction,const std::uint8_t* ctx,const float* scroll,const float* rect) noexcept {
    if(direction!=1||!bar->edf)return;
    const float view=rect[3],x=bar->left+rect[2]+kBarGap,y=bar->top,content=scroll[2];
    if(!(view>0)||!(content>0))return;
    const float knob=KnobHeight(view,content),at=y+(view-knob)*Clamp01(scroll[0]);
    const auto rectangle=[&](const float (&color)[4],float l,float t,float w,float h){
        alignas(16) float c[4]={color[0],color[1],color[2],color[3]};
        reinterpret_cast<void(__fastcall*)(void*,void*,const void*,const float*,float,float,float,float)>(bar->edf+kDrawRectRva)(
            *reinterpret_cast<void**>(bar->edf+kDrawDeviceRva),Read<void*>(ctx,0),reinterpret_cast<const void*>(bar->edf+kIdentityRva),c,l,t,w,h);
    };
    // the colours of ScrollBar_Base and ScrollBar_Knob
    static constexpr float grey[4]={201/255.f,201/255.f,201/255.f,1},blue[4]={30/255.f,97/255.f,132/255.f,178/255.f};
    static constexpr float dark[4]={83/255.f,101/255.f,109/255.f,1},orange[4]={1,83/255.f,0,1};
    const float w=kBarWidth;
    rectangle(grey,x,y,w,1);rectangle(grey,x,y+view-1,w,1);rectangle(grey,x,y+1,1,view-2);rectangle(grey,x+w-1,y+1,1,view-2);
    rectangle(blue,x+1,y+1,w-2,view-2);
    rectangle(grey,x,at,w,knob);rectangle(dark,x+1,at+1,w-2,knob-2);rectangle(grey,x+2,at+2,w-4,knob-4);rectangle(orange,x+3,at+3,w-6,knob-6);
}

inline float Margin(const void* element,std::size_t side) noexcept {
    const auto* skin=Read<const std::uint8_t*>(element,kElementSkin);return skin?Read<float>(skin,kSkinMargins+side*4):0.0f;
}
// Left/top edge of an element inside its parent: its position is the left, the
// centre or the right of it, as +0x1F0 (horizontal) and +0x1F4 (vertical) say.
inline float Edge(const void* element,std::size_t axis) noexcept {
    const auto anchor=Read<std::int32_t>(element,kElementAnchor+axis*4);
    return Read<float>(element,kElementX+axis*4)-(anchor==1?0.5f:anchor==2?1.0f:0.0f)*Read<float>(element,kElementWidth+axis*4);
}

// 0: not our list, let the game decide; 1: the row is (partly) in view; 2: scrolled out.
// The game tests the row itself next, with the scroll offset applied.
inline int RowVisible(const Bar& bar,const void* parent,const void* row) noexcept {
    if(!row||!IsOurs(bar,parent))return 0;
    const auto* scroll=Read<const float*>(parent,kElementScrollY);if(!scroll)return 0;
    const float view=Read<float>(parent,kElementHeight)-Margin(parent,1)-Margin(parent,3);
    const float top=Read<float>(row,kElementY)+Read<float>(parent,kElementOffsetY);
    return top+Read<float>(row,kElementHeight)>1.0f&&top<view-1.0f?1:2;
}

// The mouse picked a row: it is under the cursor, so do not move the list to it
// (it would run on to the end while the cursor rests on the last row).
inline void MouseFocus(const Bar& bar,std::uintptr_t edf,void* row) noexcept {
    if(auto* parent=Read<void*>(row,kElementParent);IsOurs(bar,parent))Write<std::uint8_t>(parent,kElementUserScrolled,1);
    reinterpret_cast<void(__fastcall*)(void*,bool)>(edf+kFocusRva)(row,true);
}

enum class MouseAction{None,Wheel,Drag};
inline MouseAction Update(Bar& bar,std::uintptr_t edf,void* group,void* input) noexcept {
    if(!edf||!input||!IsOurs(bar,group))return MouseAction::None;
    auto* scroll=Read<float*>(group,kElementScrollY);auto* cursor=*reinterpret_cast<std::uint8_t**>(edf+kCursorRva);
    if(!scroll||!cursor)return MouseAction::None;
    const bool held=Read<std::uint8_t>(input,kInputMouseHeld)!=0,pressed=Read<std::uint8_t>(input,kInputMousePressed)!=0;
    if(!held||bar.dragged!=scroll)bar.dragged=nullptr;
    const float content=scroll[2],view=Read<float>(group,kElementHeight)-Margin(group,1)-Margin(group,3);
    if(!(content>view))return MouseAction::None;
    // The window's position is in cursor space (1920x1080): the game's own hit test relies on that too.
    if(const auto* window=Read<const void*>(group,kElementParent);window&&held){
        const float x=Edge(window,0)+Margin(window,0)+Edge(group,0)+bar.left+Read<float>(group,kElementWidth)-Margin(group,0)-Margin(group,2)+kBarGap;
        const float y=Edge(window,1)+Margin(window,1)+Edge(group,1)+bar.top;
        const float knob=KnobHeight(view,content),room=view-knob,mx=Read<float>(cursor,kCursorX),my=Read<float>(cursor,kCursorY);
        if(pressed&&mx>=x-kBarReach&&mx<=x+kBarWidth+kBarReach&&my>=y&&my<=y+view){
            const float at=y+room*Clamp01(scroll[0]);
            bar.dragged=scroll;bar.grab=my>=at&&my<=at+knob?my-at:knob*0.5f;
        }
        if(bar.dragged==scroll){
            if(room>0)scroll[0]=scroll[1]=Clamp01((my-bar.grab-y)/room);
            Write<std::uint8_t>(group,kElementUserScrolled,1);
            Write<std::uint8_t>(cursor,kCursorSkipHover,1);
            Write<std::uint8_t>(input,kInputEatClick,1);
            return MouseAction::Drag;
        }
    }
    float wheel=Read<float>(input,kInputWheel);
    if(!std::isfinite(wheel)||wheel==0)return MouseAction::None;
    if(std::fabs(wheel)>=30)wheel/=120;              // raw Windows units
    wheel=std::clamp(wheel,-3.0f,3.0f);
    scroll[1]=Clamp01(scroll[1]-wheel*kWheelStep/(content-view));
    Write<std::uint8_t>(group,kElementUserScrolled,1);
    return MouseAction::Wheel;
}
}
