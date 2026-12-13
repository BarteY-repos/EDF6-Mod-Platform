#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

// The game's list-and-details dialogs ("Select Game Mode", room filter, ...)
// grow with every button and are centred on the 1920x1080 layout, so a long
// Mission Pack list slides under the title band. The game's own container can
// already scroll: ui::Layout measures its children each draw and, when they do
// not fit and its follow-focus byte is set, creates the scroll state, clips and
// keeps the focused child in view. This only gives the button group of a
// vertical list a height limit and turns that byte on.
namespace edf6ml::dialoglist {

// EDF.dll 678ccb46: after 80ED80 placed the buttons, before the window is sized.
constexpr std::uintptr_t kHookRva=0x810313;
constexpr std::uintptr_t kNoButtonsRva=0x810322;   // no buttons: hide the group
constexpr std::uintptr_t kHasButtonsRva=0x810330;  // size the window from the group
constexpr std::uintptr_t kFromDialogCtorRva=0x80B829;         // return address inside HUiDialogBox's constructor
constexpr std::uintptr_t kLayoutVtableRva=0x17F5DB0;              // ui::Layout
constexpr std::uintptr_t kDescriptionParamVtableRva=0x1806FD8;    // ui::HUiDescriptionDialog::InitParam
constexpr std::uintptr_t kContentsSelectParamVtableRva=0x1806FE8; // ui::HUiContentsSelectDialog::InitParam

// ui::Layout
constexpr std::size_t kElementSkin=0x98;
constexpr std::size_t kElementHeight=0x1BC;
constexpr std::size_t kElementScrollMarginTop=0x1C4;
constexpr std::size_t kElementScrollMarginBottom=0x1CC;
constexpr std::size_t kElementFollowFocus=0x260;
// skin: the "mergin" rectangle (left, top, right, bottom)
constexpr std::size_t kSkinMargins=0x30;
// InitParam
constexpr std::size_t kParamVertical=0x12C;
constexpr std::size_t kParamButtonCount=0x168;
constexpr std::size_t kParamExtraHeight=0x1B4;     // added below the list for the description

// The main frame keeps the title band (to y=102) and the key guide (from
// y=970) above every screen; a window centred on 540 may be 860 high. 118 of
// it is the dialog's own margin (64), its text line (42) and the gap (12).
constexpr float kMaxListAndExtra=860.0f-118.0f;
constexpr float kRowStep=52.0f;                    // 42 button + 10 gap
constexpr float kMinRows=3.0f;

// View height for a list that needs `content`: unchanged when it fits, else
// whole rows plus half a row, so the cut row shows that the list goes on.
inline float LimitedView(float content,float margins,float extra) noexcept {
    if(!std::isfinite(content)||!std::isfinite(margins)||content<=0.0f||margins<0.0f)return content;
    if(!std::isfinite(extra)||extra<0.0f)extra=0.0f;
    const float room=kMaxListAndExtra-extra-margins;
    if(content<=room)return content;
    float rows=std::floor((room-kRowStep*0.5f)/kRowStep);
    if(rows<kMinRows)rows=kMinRows;
    const float view=rows*kRowStep+kRowStep*0.5f;
    return view<content?view:content;
}

template<class T> inline T Read(const void* p,std::size_t off) noexcept {T v;std::memcpy(&v,static_cast<const std::uint8_t*>(p)+off,sizeof(v));return v;}
template<class T> inline void Write(void* p,std::size_t off,T v) noexcept {std::memcpy(static_cast<std::uint8_t*>(p)+off,&v,sizeof(v));}

// HUiDialogBox's constructor (80B610) hands Init (80FC50) a sliced copy of its
// argument: always the plain HUiDialogBox::InitParam, without the description
// fields. The argument itself is still in the rsi that Init saved on entry.
// `frame` is rbp inside Init: entry rsp - 0x148.
constexpr std::size_t kFrameSavedRsi=0x138;
constexpr std::size_t kFrameReturn=0x148;
inline const void* CallerParam(std::uintptr_t edf,const void* param,const void* frame) noexcept {
    if(!edf||!frame||Read<std::uintptr_t>(frame,kFrameReturn)!=edf+kFromDialogCtorRva)return param;
    return Read<const void*>(frame,kFrameSavedRsi);
}

// Returns true when the group was turned into a scrolling list.
inline bool Limit(std::uintptr_t edf,void* group,const void* param) noexcept {
    if(!edf||!group||!param)return false;
    const auto paramVtable=Read<std::uintptr_t>(param,0);
    if(paramVtable!=edf+kDescriptionParamVtableRva&&paramVtable!=edf+kContentsSelectParamVtableRva)return false;
    if(Read<std::uintptr_t>(group,0)!=edf+kLayoutVtableRva)return false;
    if(Read<std::int32_t>(param,kParamVertical)!=1||Read<std::uint64_t>(param,kParamButtonCount)==0)return false;
    float margins=0.0f;
    if(const auto* skin=Read<const std::uint8_t*>(group,kElementSkin))margins=Read<float>(skin,kSkinMargins+4)+Read<float>(skin,kSkinMargins+12);
    const float height=Read<float>(group,kElementHeight);
    const float content=height-margins;
    const float view=LimitedView(content,margins,Read<float>(param,kParamExtraHeight));
    if(!(view<content))return false;
    Write<float>(group,kElementHeight,view+margins);
    // Keep the next row in view while moving; a layout file may set its own.
    if(Read<float>(group,kElementScrollMarginTop)==0.0f&&Read<float>(group,kElementScrollMarginBottom)==0.0f){
        Write<float>(group,kElementScrollMarginTop,kRowStep);
        Write<float>(group,kElementScrollMarginBottom,kRowStep);
    }
    Write<std::uint8_t>(group,kElementFollowFocus,1);
    return true;
}
}
