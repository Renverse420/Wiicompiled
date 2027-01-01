#include "menu_pointer_state.h"

#include <algorithm>
#include <cmath>

namespace MenuPointer {
namespace {

// A push against the desk is no wish for a hand. Neither is the jitter of a mouse that lies there, however long it goes
// on: what counts is how far the mouse is from where it lay still.
constexpr float kWakeDistance = 12.0f;
constexpr float kJitter = 3.0f;
constexpr uint64_t kStillMs = 500;
constexpr uint64_t kAsleepAfterMs = 5000;
// A Wii Remote that points at the screen has its own hand back soon after the mouse was used.
constexpr uint64_t kBorrowedMs = 300;
// The game leaves the pointer alone for as long after a direction was pressed or let go.
constexpr uint32_t kFramesOfADirection = 60;
// The next menu can take a few seconds. Longer than this without one is a race, and after it the mouse has to be moved
// first: many players accelerate with its button.
constexpr uint64_t kMenuOverMs = 10000;
constexpr uint64_t kFrameMs = 100;
// A click that is still waiting when a menu comes back after so long was for what was there before.
constexpr uint64_t kClickOverMs = 500;
// So that a hand at the edge of the window does not flicker.
constexpr uint64_t kStillInsideMs = 100;
// When another button comes under the hand, the game waits for a frame without A and B before it takes them again. So
// the hand is at the place of the click for two frames first.
constexpr int kFramesBeforeClick = 2;

float Distance(Point a, Point b) noexcept {
    return std::hypot(a.x - b.x, a.y - b.y);
}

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
    left_ = false;
    if (!mouse_.known) {
        mouse_ = {.known = true, .place = place, .start = place, .last = place, .movedAt = now};
        return;
    }
    if (now - mouse_.movedAt > kStillMs) {
        mouse_.start = mouse_.last;
    }
    mouse_.place = place;
    if (Distance(place, mouse_.last) >= kJitter) {
        mouse_.last = place;
        mouse_.movedAt = now;
    }
    if (MovedAway()) {
        mouse_.resting = false;
    }
}

void State::Leave(bool lastMoveWasToTheEdge, uint64_t now) noexcept {
    if (lastMoveWasToTheEdge) {
        mouse_ = mouseBefore_;
    }
    left_ = true;
    leftAt_ = now;
}

void State::Forget() noexcept {
    mouse_ = {};
    mouseBefore_ = {};
    left_ = false;
    click_ = {};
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
    mouse_.start = mouse_.place;
    mouse_.resting = false;
    click_ = {};
}

bool State::Inside(uint64_t now) const noexcept {
    return mouse_.known && (!left_ || now - leftAt_ <= kStillInsideMs);
}

bool State::MovedAway() const noexcept {
    return Distance(mouse_.place, mouse_.start) >= kWakeDistance;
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

State::Frame State::Menu(uint32_t menu, uint32_t framesWithoutDirection, bool hasOwnHand, uint64_t now) noexcept {
    if (!menuSeen_ || now - menuAt_ > kMenuOverMs) {
        SwitchOff();
    }
    const bool sameMenu = menuSeen_ && menu == menu_;
    if (!sameMenu || click_.onPage || now - menuAt_ > kClickOverMs) {
        click_ = {}; // it was for what was there before
    }
    menuSeen_ = true;
    menu_ = menu;
    menuAt_ = now;

    Frame frame;
    const uint64_t unused = now - std::max(mouse_.movedAt, clickedAt_);
    const bool direction = sameMenu && framesWithoutDirection < kFramesOfADirection;
    if (MovedAway() || click_.active) {
        mouse_.start = mouse_.place;
        mouse_.resting = false;
        mode_ = Mode::On;
        frame.first = true;
    } else if (mode_ != Mode::Off && (direction || (hasOwnHand && unused > kBorrowedMs))) {
        SwitchOff();
        mouse_.resting = true;
    } else if (mode_ == Mode::On && unused >= kAsleepAfterMs) {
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
    const bool clickIsOver = now - pageAt_ > kClickOverMs;
    pageSeen_ = true;
    pageAt_ = now;
    Frame frame;
    if (click_.active) {
        if (click_.onPage && !clickIsOver) {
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
