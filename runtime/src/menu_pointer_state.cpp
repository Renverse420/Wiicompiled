#include "menu_pointer_state.h"

#include <algorithm>
#include <cmath>

namespace MenuPointer {
namespace {

// A push against the desk is no wish for a hand, and neither are many small ones over the minutes.
constexpr float kWakeDistance = 3.0f;
constexpr uint64_t kWakeWithinMs = 500;
constexpr uint64_t kAsleepAfterMs = 5000;
// The game leaves the pointer alone for as long after a direction was pressed or let go.
constexpr uint32_t kFramesOfADirection = 60;
// The next menu can take a few seconds. Longer than this without one is a race, and after it the mouse has to be moved
// first: many players accelerate with its button.
constexpr uint64_t kMenuOverMs = 10000;
constexpr uint64_t kFrameMs = 100;
// So that a hand at the edge of the window does not flicker.
constexpr uint64_t kStillInsideMs = 100;
// When another button comes under the hand, the game waits for a frame without A and B before it takes them again. So
// the hand is at the place of the click for two frames first.
constexpr int kFramesBeforeClick = 2;

} // namespace

std::optional<Point> PointInPicture(Point place, float windowWidth, float windowHeight, float pictureAspect) noexcept {
    if (!(windowWidth > 0.0f) || !(windowHeight > 0.0f)) {
        return std::nullopt;
    }
    float width = windowWidth;
    float height = windowHeight;
    if (pictureAspect > 0.0f) {
        width = std::min(windowWidth, windowHeight * pictureAspect);
        height = std::min(windowHeight, windowWidth / pictureAspect);
    }
    const Point inPicture{(place.x - windowWidth * 0.5f) / (width * 0.5f), (place.y - windowHeight * 0.5f) / (height * 0.5f)};
    if (!(std::abs(inPicture.x) <= 1.0f) || !(std::abs(inPicture.y) <= 1.0f)) {
        return std::nullopt;
    }
    return inPicture;
}

void State::Move(Point place, uint64_t now) noexcept {
    mouseBefore_ = mouse_;
    if (!mouse_.known || now - mouse_.movedAt > kWakeWithinMs) {
        mouse_.travel = 0.0f;
    }
    if (mouse_.known) {
        mouse_.travel += std::abs(place.x - mouse_.place.x) + std::abs(place.y - mouse_.place.y);
    }
    mouse_.known = true;
    mouse_.place = place;
    mouse_.movedAt = now;
    mouse_.resting = false;
    left_ = false;
}

void State::Leave(bool lastMoveWasToTheEdge, uint64_t now) noexcept {
    if (lastMoveWasToTheEdge) {
        mouse_ = mouseBefore_;
    }
    left_ = true;
    leftAt_ = now;
}

bool State::Press(Button button, Point place, bool alsoAController, uint64_t now) noexcept {
    const bool menu = (mode_ != Mode::Off || !alsoAController) && menuSeen_ && now - menuAt_ <= kFrameMs;
    const bool page = pageSeen_ && now - pageAt_ <= kFrameMs;
    if (!menu && !page) {
        return false;
    }
    if (!click_.active) {
        click_ = {.active = true, .held = true, .onPage = !menu, .button = button, .place = place};
    }
    return true;
}

void State::Release(Button button) noexcept {
    if (click_.button == button) {
        click_.held = false;
    }
}

void State::Drop() noexcept {
    click_ = {};
}

void State::SwitchOff() noexcept {
    mode_ = Mode::Off;
    mouse_.travel = 0.0f;
    mouse_.resting = false;
    click_ = {};
}

bool State::Inside(uint64_t now) const noexcept {
    return mouse_.known && (!left_ || now - leftAt_ <= kStillInsideMs);
}

// A quick click is over before the game has looked once, so it gets at least one frame of it.
void State::Give(Frame& frame) noexcept {
    if (!click_.held && click_.framesGiven > 0) {
        click_ = {};
        return;
    }
    ++click_.framesGiven;
    (click_.button == Button::Ok ? frame.ok : frame.back) = true;
}

State::Frame State::Menu(uint32_t menu, uint32_t framesWithoutDirection, uint64_t now) noexcept {
    if (!menuSeen_ || now - menuAt_ > kMenuOverMs) {
        SwitchOff();
    }
    const bool sameMenu = menuSeen_ && menu == menu_;
    menuSeen_ = true;
    menu_ = menu;
    menuAt_ = now;
    if (!sameMenu || click_.onPage) {
        click_ = {}; // it was for what was there before
    }

    Frame frame;
    if (mouse_.travel >= kWakeDistance || click_.active) {
        mouse_.travel = 0.0f;
        mouse_.resting = false;
        mode_ = Mode::On;
        frame.first = true;
    } else if (mode_ != Mode::Off && sameMenu && framesWithoutDirection < kFramesOfADirection) {
        mode_ = Mode::Off;
        mouse_.resting = true;
    } else if (mode_ == Mode::On && now - std::max(mouse_.movedAt, clickedAt_) >= kAsleepAfterMs) {
        mode_ = Mode::Asleep;
    }
    if (mode_ != Mode::On) {
        return frame;
    }
    // The menu that just opened may have counted a direction long ago.
    frame.first = frame.first || !sameMenu;

    const bool showClick = click_.active && click_.framesGiven == 0;
    frame.pointing = showClick || Inside(now);
    frame.place = showClick ? click_.place : mouse_.place;
    if (click_.active) {
        clickedAt_ = now;
        if (click_.framesShown < kFramesBeforeClick) {
            ++click_.framesShown;
        } else {
            Give(frame);
        }
    }
    return frame;
}

State::Frame State::Page(uint64_t now) noexcept {
    pageSeen_ = true;
    pageAt_ = now;
    Frame frame;
    if (click_.active) {
        if (click_.onPage) {
            Give(frame);
        } else {
            click_ = {};
        }
    }
    return frame;
}

std::optional<Point> State::Hand(uint64_t now) const noexcept {
    if (mode_ != Mode::On || !menuSeen_ || now - menuAt_ > kMenuOverMs) {
        return std::nullopt;
    }
    if (click_.active && click_.framesGiven == 0) {
        return click_.place;
    }
    return Inside(now) ? std::optional<Point>(mouse_.place) : std::nullopt;
}

bool State::Resting() const noexcept {
    return mouse_.resting;
}

} // namespace MenuPointer
