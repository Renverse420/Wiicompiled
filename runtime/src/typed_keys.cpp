#include "typed_keys.h"

#include <algorithm>

namespace KeyboardTyping {
namespace {

// Some frames: one may take longer, but a page that closed must not keep the keys.
constexpr uint64_t kWaitMs = 250;
// More than any field of the game takes.
constexpr size_t kMostTyped = 64;

} // namespace

void TypedKeys::Wait(Mode mode, uint64_t now) {
    if (!Waiting(now) || mode != mode_) {
        typed_.clear();
        held_.clear();
    }
    asked_ = true;
    askedAt_ = now;
    mode_ = mode;
}

bool TypedKeys::Waiting(uint64_t now) const noexcept {
    return asked_ && now - askedAt_ <= kWaitMs;
}

Mode TypedKeys::WaitingFor() const noexcept {
    return mode_;
}

bool TypedKeys::Press(uint32_t key, char16_t types, bool repeat, uint64_t now) {
    if (!Waiting(now)) {
        return false;
    }
    if (!repeat) {
        held_.push_back(key);
    } else if (std::find(held_.begin(), held_.end(), key) == held_.end()) {
        return false; // it was held before, for something else
    } else if (types == kOk || types == kBack) {
        return true; // once is enough
    }
    Add(types);
    return true;
}

void TypedKeys::Release(uint32_t key) noexcept {
    std::erase(held_, key);
}

void TypedKeys::ReleaseAll() noexcept {
    held_.clear();
}

void TypedKeys::Paste(std::u16string_view text) {
    for (const char16_t character : text.substr(0, text.find_first_of(u"\r\n"))) {
        if (character >= u' ') {
            Add(character);
        }
    }
}

void TypedKeys::Add(char16_t character) {
    const bool digit = character >= u'0' && character <= u'9';
    const bool control = character == kDelete || character == kOk || character == kBack;
    if (character != 0 && typed_.size() < kMostTyped && (digit || control || mode_ == Mode::Text)) {
        typed_.push_back(character);
    }
}

std::u16string TypedKeys::Take(size_t most) {
    const std::u16string taken = typed_.substr(0, most);
    typed_.erase(0, taken.size());
    return taken;
}

} // namespace KeyboardTyping
