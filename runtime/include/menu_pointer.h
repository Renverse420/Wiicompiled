#pragma once

// The mouse as the hand in the game's menus: it moves the hand that a Wii Remote has there, the left button is A and
// the right one is B. The game goes on taking the player's own controller for what it is, in the races nothing changes.

#include <aurora/event.h>

namespace MenuPointer {

// Once Aurora is there.
void Initialize() noexcept;
void HandleEvents(const AuroraEvent* events) noexcept;

bool Enabled() noexcept;
void SetEnabled(bool enabled) noexcept;

// The computer's own cursor has to go: the game draws its hand there, or the controller is used again.
bool HidesCursor() noexcept;

} // namespace MenuPointer
