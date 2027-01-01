// What the keys of a computer's keyboard mean: the events as SDL and aurora give them, with made-up layouts.
#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_timer.h>

#include <aurora/input.hpp>

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>

namespace {
uint64_t g_now = 1000;
bool g_blocked = false;
bool g_french = false;
std::string g_clipboard;

// A bit of an American and of a French keyboard.
SDL_Keycode TestKey(SDL_Scancode key, SDL_Keymod modifiers, bool) {
    const bool shift = (modifiers & SDL_KMOD_SHIFT) != 0;
    const bool capital = shift != ((modifiers & SDL_KMOD_CAPS) != 0);
    if (key == SDL_SCANCODE_Q || key == SDL_SCANCODE_A) {
        const bool a = (key == SDL_SCANCODE_A) != g_french;
        return static_cast<SDL_Keycode>((a ? 'a' : 'q') - (capital ? 32 : 0));
    }
    if (key >= SDL_SCANCODE_A && key <= SDL_SCANCODE_Z) {
        return static_cast<SDL_Keycode>('a' + (key - SDL_SCANCODE_A) - (capital ? 32 : 0));
    }
    switch (key) {
    case SDL_SCANCODE_2: return g_french ? (shift ? '2' : (modifiers & SDL_KMOD_MODE) != 0 ? '~' : 0xE9) : shift ? '@' : '2';
    case SDL_SCANCODE_0: return g_french ? (shift ? '0' : 0xE0) : shift ? ')' : '0';
    case SDL_SCANCODE_SPACE: return SDLK_SPACE;
    case SDL_SCANCODE_BACKSLASH: return '\\';
    case SDL_SCANCODE_TAB: return SDLK_TAB;
    case SDL_SCANCODE_DELETE: return SDLK_DELETE;
    default: return SDL_SCANCODE_TO_KEYCODE(key);
    }
}
char* TestClipboard() {
    char* text = static_cast<char*>(std::malloc(g_clipboard.size() + 1));
    std::memcpy(text, g_clipboard.c_str(), g_clipboard.size() + 1);
    return text;
}
Uint64 TestTicks() {
    return g_now;
}
} // namespace

#define SDL_GetKeyFromScancode TestKey
#define SDL_GetClipboardText TestClipboard
#define SDL_GetTicks TestTicks
#define SDL_free std::free
#include "../src/keyboard_typing.cpp"
#undef SDL_GetKeyFromScancode
#undef SDL_GetClipboardText
#undef SDL_GetTicks
#undef SDL_free

namespace InputBindings {
bool InputBlocked() noexcept { return g_blocked; }
}
namespace aurora::input {
LayerId register_layer(const LayerDescriptor&) { return 1; }
}

using namespace aurora::input;
using KeyboardTyping::kBack;
using KeyboardTyping::kDelete;
using KeyboardTyping::kOk;
using KeyboardTyping::Mode;

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
    if (!ok) {
        std::printf("  FAIL: %s\n", what);
        ++g_failures;
    }
}

std::u16string Ask(Mode mode = Mode::Text) {
    g_now += 17;
    return KeyboardTyping::Take(mode, 30);
}

EventResult Key(SDL_Scancode key, int modifiers, bool pressed, bool repeat = false) {
    return KeyboardTyping::OnInput({.source = {.kind = InputSource::Kind::Keyboard},
                                    .payload = InputEvent::KeyChanged{.scancode = key,
                                                                      .modifiers = static_cast<SDL_Keymod>(modifiers),
                                                                      .pressed = pressed,
                                                                      .repeat = repeat}},
                                   nullptr);
}

// True if the key was typed, and so not a button as well.
bool Tap(SDL_Scancode key, int modifiers = SDL_KMOD_NONE) {
    const bool typed = Key(key, modifiers, true) == EventResult::Consume;
    Key(key, modifiers, false);
    return typed;
}

void TestLetters() {
    Check(!Tap(SDL_SCANCODE_W), "without a keyboard in the game W is a button");
    Ask();
    Check(Tap(SDL_SCANCODE_LSHIFT) && Tap(SDL_SCANCODE_W, SDL_KMOD_LSHIFT) && Tap(SDL_SCANCODE_A) &&
              Tap(SDL_SCANCODE_S, SDL_KMOD_CAPS) && Tap(SDL_SCANCODE_D, SDL_KMOD_CAPS | SDL_KMOD_RSHIFT) &&
              Tap(SDL_SCANCODE_SPACE) && Tap(SDL_SCANCODE_2) && Tap(SDL_SCANCODE_2, SDL_KMOD_LSHIFT) &&
              Tap(SDL_SCANCODE_BACKSLASH),
          "a typed key was a button, too");
    Check(Ask() == u"WaSd 2@\\", "the letters are not what was typed");
    Check(Tap(SDL_SCANCODE_TAB) && Tap(SDL_SCANCODE_F5) && Tap(SDL_SCANCODE_DELETE) && Ask().empty(),
          "a key that is no letter");
}

void TestOtherLayout() {
    g_french = true;
    Ask();
    Tap(SDL_SCANCODE_Q);
    Tap(SDL_SCANCODE_2);
    Tap(SDL_SCANCODE_2, SDL_KMOD_LSHIFT);
    Tap(SDL_SCANCODE_2, SDL_KMOD_MODE);
    Check(Ask() == u"a\u00E92~", "a French keyboard");
#if !defined(__APPLE__)
    Tap(SDL_SCANCODE_2, SDL_KMOD_RALT);
    Tap(SDL_SCANCODE_2, SDL_KMOD_LALT);
    Check(Ask() == u"~", "Alt Gr on Windows is the right Alt key");
#endif
    Ask(Mode::Digits);
    Tap(SDL_SCANCODE_2);
    Tap(SDL_SCANCODE_0);
    Tap(SDL_SCANCODE_1);
    Tap(SDL_SCANCODE_9);
    Check(Ask(Mode::Digits) == u"2019", "the digits need no Shift on the number pad");
    g_french = false;
}

void TestNumberPad() {
    for (const Mode mode : {Mode::Digits, Mode::Text}) {
        Ask(mode);
        Tap(SDL_SCANCODE_KP_0);
        Tap(SDL_SCANCODE_KP_1, SDL_KMOD_NUM);
        Tap(SDL_SCANCODE_KP_9);
        Tap(SDL_SCANCODE_KP_MINUS);
        Tap(SDL_SCANCODE_KP_ENTER);
        Check(Ask(mode) == (mode == Mode::Digits ? u"019\r" : u"019-\r"), "the number pad");
    }
}

void TestKeysThatAreNoLetters() {
    Ask();
    Tap(SDL_SCANCODE_BACKSPACE);
    Tap(SDL_SCANCODE_RETURN);
    Tap(SDL_SCANCODE_ESCAPE);
    Check(Ask() == std::u16string{kDelete, kOk, kBack}, "Backspace, Enter and Escape");
    Check(Tap(SDL_SCANCODE_RETURN, SDL_KMOD_LALT) && Ask().empty(), "Alt and Enter is for the window");
    for (const SDL_Scancode arrow : {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT}) {
        Check(!Tap(arrow), "the arrows belong to the cursor in the game");
    }
    Check(Tap(SDL_SCANCODE_S, SDL_KMOD_LCTRL) && Tap(SDL_SCANCODE_W, SDL_KMOD_LGUI) && Ask().empty(),
          "a shortcut is no letter");
}

void TestPasting() {
    Ask();
    g_clipboard = "K\xC3\xB6nig \xE2\x98\x85\xF0\x9F\x98\x80!\nmore"; // a star, and a face that does not fit
    Check(Tap(SDL_SCANCODE_V, SDL_KMOD_LCTRL) && Ask() == u"K\u00F6nig \u2605!", "Ctrl and V");
    g_clipboard = "a\xC3";
    Check(Tap(SDL_SCANCODE_INSERT, SDL_KMOD_LSHIFT) && Ask() == u"a", "Shift and Insert, and a letter cut in half");
    g_clipboard = "x";
    Key(SDL_SCANCODE_V, SDL_KMOD_LGUI, true);
    Key(SDL_SCANCODE_V, SDL_KMOD_LGUI, true, true);
    Key(SDL_SCANCODE_V, SDL_KMOD_LGUI, false);
    Check(Ask() == u"x", "holding it pasted again");
    g_clipboard = " 1234-5678-9012\n";
    Ask(Mode::Digits);
    Tap(SDL_SCANCODE_V, SDL_KMOD_LCTRL);
    Check(Ask(Mode::Digits) == u"123456789012", "a code with lines in it");
}

void TestOverlayOpen() {
    Ask();
    g_blocked = true;
    Check(!KeyboardTyping::Active() && !Tap(SDL_SCANCODE_A) && Ask().empty(), "typed behind the F10 menu");
    g_blocked = false;
    Check(KeyboardTyping::Active() && Tap(SDL_SCANCODE_A) && Ask() == u"a", "typing does not go on after the F10 menu");
    g_now += 300;
    Check(!KeyboardTyping::Active(), "the keys stayed with a page that is gone");
}

void TestOtherSources() {
    Ask();
    const InputEvent click{.source = {.kind = InputSource::Kind::Mouse}, .payload = InputEvent::PointerChanged{}};
    Check(KeyboardTyping::OnInput(click, nullptr) == EventResult::Pass, "the mouse is not the keyboard's");
    Key(SDL_SCANCODE_BACKSPACE, 0, true);
    KeyboardTyping::OnInput({.source = {.kind = InputSource::Kind::Keyboard}, .payload = InputEvent::Cancelled{}}, nullptr);
    Ask();
    Key(SDL_SCANCODE_BACKSPACE, 0, true, true);
    Check(Ask().empty(), "a key went on after the window lost the keyboard");
}

} // namespace

int main() {
    KeyboardTyping::Initialize();
    TestLetters();
    TestOtherLayout();
    TestNumberPad();
    TestKeysThatAreNoLetters();
    TestPasting();
    TestOverlayOpen();
    TestOtherSources();
    if (g_failures == 0) {
        std::printf("keyboard typing: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
