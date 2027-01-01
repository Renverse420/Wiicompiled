// keyboard_typing.cpp - The computer's keyboard types in the game
//
// The letters come from the key and the player's keyboard layout, not from SDL's text input: that one also brings up a
// language's input window and, on a Steam Deck, a second keyboard over the game's. Only accents that take two keys are
// missing that way.
//
// No keyboard in the game has Russian, Greek, Arabic, Hebrew or Thai letters. Where the computer's has them, its keys type
// the letters of an American keyboard, as SDL has them in its events anyway.
#include "keyboard_typing.h"

#include "input_bindings.h"

#include <aurora/input.hpp>

#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_timer.h>

#include <string_view>

namespace KeyboardTyping {
namespace {

using KeyChanged = aurora::input::InputEvent::KeyChanged;

TypedKeys g_typed;

uint64_t Now() {
    return SDL_GetTicks();
}

bool IsArrow(SDL_Scancode key) {
    return key == SDL_SCANCODE_UP || key == SDL_SCANCODE_DOWN || key == SDL_SCANCODE_LEFT || key == SDL_SCANCODE_RIGHT;
}

bool IsPaste(const KeyChanged& key) {
    if (key.scancode == SDL_SCANCODE_INSERT) {
        return (key.modifiers & SDL_KMOD_SHIFT) != 0;
    }
    return (key.modifiers & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0 && (key.modifiers & SDL_KMOD_ALT) == 0 &&
           key.keycode == SDLK_V;
}

// SDL's own test for a keyboard without Latin letters. The keycodes in its events are an American keyboard's then.
bool HasOtherLetters() {
    for (const SDL_Scancode key : {SDL_SCANCODE_A, SDL_SCANCODE_B, SDL_SCANCODE_C, SDL_SCANCODE_D}) {
        if (SDL_GetKeyFromScancode(key, SDL_KMOD_NONE, false) <= 0xFF) {
            return false;
        }
    }
    return true;
}

// What the key types on an American keyboard.
SDL_Keycode American(const KeyChanged& key) {
    const bool shift = (key.modifiers & SDL_KMOD_SHIFT) != 0;
    if (key.keycode >= SDLK_A && key.keycode <= SDLK_Z) {
        const bool capital = shift != ((key.modifiers & SDL_KMOD_CAPS) != 0);
        return capital ? key.keycode - ('a' - 'A') : key.keycode;
    }
    constexpr std::string_view below = "`1234567890-=[]\\;',./";
    constexpr std::string_view above = "~!@#$%^&*()_+{}|:\"<>?";
    const size_t at = shift && key.keycode <= 0x7F ? below.find(static_cast<char>(key.keycode)) : std::string_view::npos;
    return at != std::string_view::npos ? static_cast<SDL_Keycode>(above[at]) : key.keycode;
}

// The number pad's keys mean the same on every layout, with and without Num Lock.
char16_t NumberPadKey(SDL_Scancode key) {
    if (key >= SDL_SCANCODE_KP_1 && key <= SDL_SCANCODE_KP_9) {
        return static_cast<char16_t>(u'1' + (key - SDL_SCANCODE_KP_1));
    }
    switch (key) {
    case SDL_SCANCODE_KP_0: return u'0';
    case SDL_SCANCODE_KP_PERIOD: return u'.';
    case SDL_SCANCODE_KP_DIVIDE: return u'/';
    case SDL_SCANCODE_KP_MULTIPLY: return u'*';
    case SDL_SCANCODE_KP_MINUS: return u'-';
    case SDL_SCANCODE_KP_PLUS: return u'+';
    default: return 0;
    }
}

// What a key types: a letter, one of the three keys that are none, or 0.
char16_t Types(const KeyChanged& key, Mode mode) {
    switch (key.scancode) {
    case SDL_SCANCODE_BACKSPACE: return kDelete;
    case SDL_SCANCODE_ESCAPE: return kBack;
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
        return (key.modifiers & SDL_KMOD_ALT) == 0 ? kOk : 0; // with Alt: full screen
    default: break;
    }
    SDL_Keymod modifiers = key.modifiers;
    SDL_Keymod shortcut = SDL_KMOD_CTRL | SDL_KMOD_GUI;
#if !defined(__APPLE__) // there both Alt keys type letters
    shortcut |= SDL_KMOD_LALT;
    if ((modifiers & SDL_KMOD_RALT) != 0) { // Alt Gr on Windows, where SDL has its letters under the other name
        modifiers = static_cast<SDL_Keymod>((modifiers & ~SDL_KMOD_RALT) | SDL_KMOD_MODE);
    }
#endif
    if ((modifiers & shortcut) != 0) {
        return 0;
    }
    if (const char16_t number = NumberPadKey(key.scancode)) {
        return number;
    }
    // A French keyboard has the digits behind Shift. Where only digits can be typed, nobody has to hold it.
    if (mode == Mode::Digits && key.scancode >= SDL_SCANCODE_1 && key.scancode <= SDL_SCANCODE_0) {
        return static_cast<char16_t>(key.scancode == SDL_SCANCODE_0 ? u'0' : u'1' + (key.scancode - SDL_SCANCODE_1));
    }
    SDL_Keycode letter = SDL_GetKeyFromScancode(key.scancode, modifiers, false);
    if ((modifiers & SDL_KMOD_MODE) == 0 && HasOtherLetters()) {
        // Such a keyboard can have a sign where the American one has a letter or a digit. A name needs those more.
        const bool isDigit = key.keycode >= SDLK_0 && key.keycode <= SDLK_9 && (modifiers & SDL_KMOD_SHIFT) == 0;
        if (letter > 0xFF || isDigit || (key.keycode >= SDLK_A && key.keycode <= SDLK_Z)) {
            letter = American(key);
        }
    }
    const bool isLetter = letter >= u' ' && letter != SDLK_DELETE && letter <= 0xFFFF && (letter < 0xD800 || letter > 0xDFFF);
    return isLetter ? static_cast<char16_t>(letter) : 0;
}

// The letters that fit into one place, which is all the game has.
std::u16string FromUtf8(const char* text) {
    std::u16string result;
    for (const auto* at = reinterpret_cast<const uint8_t*>(text); *at != 0;) {
        const int more = *at < 0x80 ? 0 : (*at & 0xE0) == 0xC0 ? 1 : (*at & 0xF0) == 0xE0 ? 2 : (*at & 0xF8) == 0xF0 ? 3 : -1;
        uint32_t letter = more == 0 ? *at : more < 0 ? 0 : *at & (0x3Fu >> more);
        ++at;
        for (int i = 0; i < more; ++i, ++at) {
            if ((*at & 0xC0) != 0x80) {
                letter = 0;
                break;
            }
            letter = letter << 6 | (*at & 0x3Fu);
        }
        if (letter != 0 && letter <= 0xFFFF && (letter < 0xD800 || letter > 0xDFFF)) {
            result.push_back(static_cast<char16_t>(letter));
        }
    }
    return result;
}

// Before the controllers, so that a key is typed or a button, and never both.
aurora::input::EventResult OnInput(const aurora::input::InputEvent& event, void*) {
    using namespace aurora::input;
    if (event.source.kind != InputSource::Kind::Keyboard) {
        return EventResult::Pass;
    }
    if (event.payload.is<InputEvent::Cancelled>()) {
        g_typed.ReleaseAll();
        return EventResult::Pass;
    }
    const KeyChanged* key = event.payload.get_if<KeyChanged>();
    if (key == nullptr) {
        return EventResult::Pass;
    }
    if (!key->pressed) {
        g_typed.Release(key->scancode);
        return EventResult::Pass;
    }
    // The arrows stay with the keyboard in the game, whose cursor they move.
    if (!Active() || IsArrow(key->scancode)) {
        return EventResult::Pass;
    }
    const bool paste = IsPaste(*key);
    if (!g_typed.Press(key->scancode, paste ? 0 : Types(*key, g_typed.WaitingFor()), key->repeat, Now())) {
        return EventResult::Pass;
    }
    if (paste && !key->repeat) {
        if (char* text = SDL_GetClipboardText()) {
            g_typed.Paste(FromUtf8(text));
            SDL_free(text);
        }
    }
    return EventResult::Consume;
}

} // namespace

void Initialize() noexcept {
    static const aurora::input::LayerId layer = aurora::input::register_layer({
        .label = "keyboard typing",
        .priority = aurora::input::kImGuiLayerPriority - 50,
        .onEvent = OnInput,
    });
    (void)layer;
}

std::u16string Take(Mode mode, size_t most) {
    g_typed.Wait(mode, Now());
    return g_typed.Take(most);
}

bool Active() noexcept {
    return g_typed.Waiting(Now()) && !InputBindings::InputBlocked();
}

} // namespace KeyboardTyping
