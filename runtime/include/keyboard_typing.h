#pragma once

// The computer's keyboard for the keyboards and number pads in the game, whatever controller the player has.

#include "typed_keys.h"

namespace KeyboardTyping {

// Once Aurora is there.
void Initialize() noexcept;

// What was typed since the last call. Call it once per frame while the keyboard in the game takes input: only then the
// keys are typed, and not also the buttons of a controller.
std::u16string Take(Mode mode, size_t most);

// The keys are being typed right now, so they are no hotkeys either.
bool Active() noexcept;

} // namespace KeyboardTyping
