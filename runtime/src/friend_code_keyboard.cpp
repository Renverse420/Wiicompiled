// friend_code_keyboard.cpp - The computer's keyboard on the game's number pad for friend codes
//
// Mods take the same page for codes of their own, for example to join a room.
#include "abi_bridge.h"
#include "guest_abi/guest_region.h"
#include "guest_function_imports.h"
#include "keyboard_typing.h"
#include "memory.h"
#include "runtime_product.h"

#include <cstdint>
#include <optional>

namespace {

// UI::RegisterFriendPage
constexpr uint32_t kDigitButtonsOffset = 0x44;
constexpr uint32_t kPushButtonSize = 0x254;
constexpr uint32_t kDigitButtonCount = 10;
constexpr uint32_t kButtonDigitOffset = 0x240;
constexpr uint32_t kOkButtonOffset = 0x19E0;
constexpr uint32_t kCodeOffset = 0x1C34;
constexpr uint32_t kBackButtonOffset = 0x1EA8;
constexpr uint32_t kPageStateOffset = 0x8;
constexpr uint32_t kPageStateActive = 4;
constexpr uint32_t kVtableGetTypeInfoOffset = 0x60;
constexpr size_t kFriendCodeDigits = 12;

bool IsFocusedRegisterFriendPage(uint32_t page) {
    try {
        const uint32_t vtable = Memory::Read32(page);
        return Memory::Read32(vtable + kVtableGetTypeInfoOffset) == MKW_GADDR(8061E804) &&
               Memory::Read32(page + kPageStateOffset) == kPageStateActive;
    } catch (const Memory::AccessViolation&) {
        return false;
    }
}

std::optional<uint32_t> DigitButton(uint32_t page, uint32_t digit) {
    for (uint32_t i = 0; i < kDigitButtonCount; ++i) {
        const uint32_t button = page + kDigitButtonsOffset + i * kPushButtonSize;
        if (Memory::Read32(button + kButtonDigitOffset) == digit) {
            return button;
        }
    }
    return std::nullopt;
}

// PushButton::HandleClick: what the button does on this page, which a mod may have changed.
void Click(CpuContext* ctx, uint32_t button) {
    ctx->gpr[3] = button;
    ctx->gpr[4] = 0;
    ctx->gpr[5] = 0;
    InvokeIndirectCpu(MKW_GADDR(805BE358), ctx);
}

// NumericEditBox::HasFullDigits
bool IsCodeComplete(CpuContext* ctx, uint32_t page) {
    ctx->gpr[3] = page + kCodeOffset;
    InvokeIndirectCpu(MKW_GADDR(805C9FE8), ctx);
    return ctx->gpr[3] != 0;
}

// False when the page is done with the code.
bool Type(CpuContext* ctx, uint32_t page, char16_t key) {
    if (key == KeyboardTyping::kDelete) {
        ctx->gpr[3] = page;
        MKW_GUEST_FUNC(8061E3B4)(ctx);
    } else if (key == KeyboardTyping::kOk) {
        if (IsCodeComplete(ctx, page)) {
            Click(ctx, page + kOkButtonOffset);
            return false;
        }
    } else if (key == KeyboardTyping::kBack) {
        Click(ctx, page + kBackButtonOffset);
        return false;
    } else if (const std::optional<uint32_t> button = DigitButton(page, key - u'0')) {
        ctx->gpr[3] = page;
        ctx->gpr[4] = *button;
        ctx->gpr[5] = 0;
        MKW_GUEST_FUNC(8061E348)(ctx);
    }
    return true;
}

} // namespace

// Page::CheckActions, only ever called for the topmost page.
extern "C" void Page_CheckActions_80601c64(CpuContext* ctx) {
    const uint32_t page = ctx->gpr[3];
    MKW_GUEST_FUNC(80601C64)(ctx);

    if (!RuntimeProduct::IsRetroRewind() || !IsFocusedRegisterFriendPage(page)) {
        return;
    }
    for (const char16_t key : KeyboardTyping::Take(KeyboardTyping::Mode::Digits, kFriendCodeDigits)) {
        if (!Type(ctx, page, key)) {
            break;
        }
    }
}

REGISTER_NATIVE_FUNCTION_AS(0x80601C64, Page_CheckActions_80601c64, "Page_CheckActions_80601c64");
