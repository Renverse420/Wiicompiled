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
enum class Layout { American, Dvorak, French, Russian, Hebrew, Thai } g_layout = Layout::American;
std::string g_clipboard;

// A bit of each of these keyboards. Which of their letters it is doesn't matter for the last three.
SDL_Keycode TestKey(SDL_Scancode key, SDL_Keymod modifiers, bool) {
    const bool shift = (modifiers & SDL_KMOD_SHIFT) != 0;
    const bool capital = shift != ((modifiers & SDL_KMOD_CAPS) != 0);
    const bool isLetter = key >= SDL_SCANCODE_A && key <= SDL_SCANCODE_Z;
    const int number = key - SDL_SCANCODE_A;
    switch (g_layout) {
    case Layout::American: break;
    case Layout::Dvorak:
        if (key == SDL_SCANCODE_V) return 'k';
        if (key == SDL_SCANCODE_PERIOD) return 'v';
        break;
    case Layout::French:
        if (key == SDL_SCANCODE_A) return capital ? 'Q' : 'q';
        if (key == SDL_SCANCODE_Q) return capital ? 'A' : 'a';
        if (key == SDL_SCANCODE_2) return shift ? '2' : (modifiers & SDL_KMOD_MODE) != 0 ? '~' : 0xE9;
        if (key == SDL_SCANCODE_0) return shift ? '0' : 0xE0;
        break;
    case Layout::Russian:
        if (isLetter) return (capital ? 0x410 : 0x430) + number;
        if (key == SDL_SCANCODE_SEMICOLON) return capital ? 0x416 : 0x436;
        if (key == SDL_SCANCODE_PERIOD) return capital ? 0x42E : 0x44E;
        if (key == SDL_SCANCODE_SLASH) return shift ? ',' : '.';
        if (key == SDL_SCANCODE_2 && shift) return '"';
        if (key == SDL_SCANCODE_3 && shift) return 0x2116;
        break;
    case Layout::Hebrew:
        if (isLetter && shift) return 'A' + number;
        if (key == SDL_SCANCODE_Q) return '/';
        if (key == SDL_SCANCODE_W) return '\'';
        if (key == SDL_SCANCODE_E && (modifiers & SDL_KMOD_MODE) != 0) return 0x20AC;
        if (isLetter) return 0x5D0 + number;
        break;
    case Layout::Thai:
        if (isLetter) return 0xE01 + number;
        if (key == SDL_SCANCODE_2) return shift ? 0xE51 : '/';
        if (key == SDL_SCANCODE_3) return shift ? 0xE52 : '_';
        break;
    }
    if (isLetter) return (capital ? 'A' : 'a') + number;
    switch (key) {
    case SDL_SCANCODE_2: return shift ? '@' : '2';
    case SDL_SCANCODE_3: return shift ? '#' : '3';
    case SDL_SCANCODE_0: return shift ? ')' : '0';
    case SDL_SCANCODE_SEMICOLON: return shift ? ':' : ';';
    case SDL_SCANCODE_PERIOD: return shift ? '>' : '.';
    case SDL_SCANCODE_SLASH: return shift ? '?' : '/';
    case SDL_SCANCODE_SPACE: return SDLK_SPACE;
    case SDL_SCANCODE_BACKSLASH: return '\\';
    case SDL_SCANCODE_TAB: return SDLK_TAB;
    case SDL_SCANCODE_DELETE: return SDLK_DELETE;
    default: return SDL_SCANCODE_TO_KEYCODE(key);
    }
}
// The keycode SDL puts into the key's event: without the modifiers, on a French keyboard the digit, and from an American
// keyboard where the player's has no Latin letters.
SDL_Keycode EventKey(SDL_Scancode key) {
    const Layout layout = g_layout;
    if (layout >= Layout::Russian) g_layout = Layout::American;
    const bool digit = layout == Layout::French && key >= SDL_SCANCODE_1 && key <= SDL_SCANCODE_0;
    const SDL_Keycode keycode = TestKey(key, digit ? SDL_KMOD_LSHIFT : SDL_KMOD_NONE, true);
    g_layout = layout;
    return keycode;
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
                                                                      .keycode = EventKey(key),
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

void TestFrenchKeyboard() {
    g_layout = Layout::French;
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
    g_layout = Layout::American;
}

void TestOtherLetters() {
    Ask();
    g_layout = Layout::Russian;
    for (const SDL_Scancode key : {SDL_SCANCODE_I, SDL_SCANCODE_V, SDL_SCANCODE_A, SDL_SCANCODE_N}) {
        Tap(key, key == SDL_SCANCODE_I ? SDL_KMOD_LSHIFT : SDL_KMOD_NONE);
    }
    Tap(SDL_SCANCODE_A, SDL_KMOD_CAPS);
    Tap(SDL_SCANCODE_A, SDL_KMOD_CAPS | SDL_KMOD_LSHIFT);
    Check(Ask() == u"IvanAa", "a Russian keyboard can't type a name");
    Tap(SDL_SCANCODE_2);
    Tap(SDL_SCANCODE_2, SDL_KMOD_LSHIFT);
    Tap(SDL_SCANCODE_SLASH);
    Tap(SDL_SCANCODE_SLASH, SDL_KMOD_LSHIFT);
    Check(Ask() == u"2\".,", "a Russian keyboard's own signs are gone");
    Tap(SDL_SCANCODE_3, SDL_KMOD_LSHIFT);
    Tap(SDL_SCANCODE_PERIOD);
    Tap(SDL_SCANCODE_SEMICOLON);
    Tap(SDL_SCANCODE_SEMICOLON, SDL_KMOD_LSHIFT);
    Check(Ask() == u"#.;:", "where a Russian keyboard has a letter and the American one has none");
    Check(Tap(SDL_SCANCODE_F5) && Tap(SDL_SCANCODE_DELETE) && Tap(SDL_SCANCODE_S, SDL_KMOD_LCTRL) && Ask().empty(),
          "a key that is no letter on a Russian keyboard");

    g_layout = Layout::Hebrew;
    for (const SDL_Scancode key : {SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_A}) {
        Tap(key);
        Tap(key, SDL_KMOD_LSHIFT);
    }
    Check(Ask() == u"qQwWaA", "letters that are signs on a Hebrew keyboard");
    Tap(SDL_SCANCODE_E, SDL_KMOD_MODE);
    Check(Ask() == u"\u20AC", "Alt Gr on a Hebrew keyboard");

    g_layout = Layout::Thai;
    Tap(SDL_SCANCODE_A);
    Tap(SDL_SCANCODE_2);
    Tap(SDL_SCANCODE_3);
    Tap(SDL_SCANCODE_2, SDL_KMOD_LSHIFT);
    Check(Ask() == u"a23@", "digits that are signs on a Thai keyboard");
    Ask(Mode::Digits);
    Tap(SDL_SCANCODE_2);
    Tap(SDL_SCANCODE_A);
    Check(Ask(Mode::Digits) == u"2", "the number pad and a Thai keyboard");
    g_layout = Layout::American;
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
    Ask();
    g_clipboard = "x";
    for (const Layout layout : {Layout::French, Layout::Russian, Layout::Hebrew, Layout::Thai}) {
        g_layout = layout;
        Tap(SDL_SCANCODE_V, SDL_KMOD_LCTRL);
        Check(Ask() == u"x", "Ctrl and V on another keyboard");
    }
    g_layout = Layout::Dvorak;
    Tap(SDL_SCANCODE_V, SDL_KMOD_LCTRL);
    Check(Ask().empty(), "Ctrl and K pasted on a Dvorak keyboard");
    Tap(SDL_SCANCODE_PERIOD, SDL_KMOD_LCTRL);
    Check(Ask() == u"x", "Ctrl and V on a Dvorak keyboard");
    g_layout = Layout::American;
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
    TestFrenchKeyboard();
    TestOtherLetters();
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
