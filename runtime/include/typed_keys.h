#pragma once

// What is typed on the computer's keyboard while a keyboard or a number pad of the game is open. Knows neither the game
// nor SDL: keyboard_typing.cpp brings both together. Times are milliseconds.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace KeyboardTyping {

enum class Mode : uint32_t { Digits = 1, Text = 2 };

// Three keys that are no letters, among the letters.
constexpr char16_t kDelete = 0x08;
constexpr char16_t kOk = 0x0D;
constexpr char16_t kBack = 0x1B;

class TypedKeys {
public:
    // Something in the game waits for keys. It has to say so again in every frame. After a pause, and for something else,
    // it begins anew: without what was typed before and without the keys that are still held.
    void Wait(Mode mode, uint64_t now);
    bool Waiting(uint64_t now) const noexcept;
    Mode WaitingFor() const noexcept;

    // True if the key was typed, also when it means nothing there: then it is no button of a controller. types: the
    // letter or one of the three above, 0 for none.
    bool Press(uint32_t key, char16_t types, bool repeat, uint64_t now);
    void Release(uint32_t key) noexcept;
    void ReleaseAll() noexcept;
    void Paste(std::u16string_view text);

    // What was typed, the oldest first. The rest stays for the next time.
    std::u16string Take(size_t most);

private:
    void Add(char16_t character);

    bool asked_ = false;
    uint64_t askedAt_ = 0;
    Mode mode_ = Mode::Digits;
    std::u16string typed_;
    std::vector<uint32_t> held_;
};

} // namespace KeyboardTyping
