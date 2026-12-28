#pragma once

#include <algui/algui.h>

#include "extras_util.h"

#include <cstdint>

namespace {

/// 弹层的魔数：popup_state() 靠它把状态取出来（menu/combo/tooltip/date_box 也用它）。
constexpr uint32_t kPopupMagic = 0x504F5055u;   // 'POPU'

/// 这一层里有两种东西，共用一个类和一份状态（生命周期、命中、样式完全一样）：
/// kind = 0 底板：铺满窗口，点它 = 轻关闭
/// kind = 1 内容容器：往它上面 add 孩子
struct PopupState {
    uint32_t    magic;
    int32_t     kind;
    alg_widget owner;          ///< 谁弹的（owner 销毁时弹层跟着关）
    alg_widget catcher;        ///< 底板（只有顶层有）
    alg_widget panel;          ///< 内容容器
    alg_widget parent_popup;   ///< 父层的内容容器（0 = 顶层）—— 子菜单就是靠它叠起来
    int32_t     close_on_outside;
    alg_window os_window;      ///< 非 NULL = 由独立跨窗口 OS 弹窗承载
    alg_widget prev_focus;     ///< 顶层底板打开前宿主窗口的焦点控件（owner 不可见时归还）
};

PopupState* popup_state(alg_widget w) {
    return static_cast<PopupState*>(state_of(w, kPopupMagic));
}

} // namespace
