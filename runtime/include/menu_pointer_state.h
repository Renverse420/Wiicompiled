#pragma once

// When the mouse is the hand in the menus, where it points and when a click counts. Knows neither the game nor the
// window: menu_pointer.cpp brings both together. Times are milliseconds, places are in the window.

#include <cstdint>
#include <optional>

namespace MenuPointer {

struct Point {
    float x = 0.0f;
    float y = 0.0f;
};

// Where a place in the window is in the picture: -1 to 1 from the left and from the top, nothing for the black bars
// beside it. The picture has this aspect ratio, or fills the window (0).
std::optional<Point> PointInPicture(Point place, float windowWidth, float windowHeight, float pictureAspect) noexcept;

enum class Button : uint8_t { Ok, Back };

class State {
public:
    void Move(Point place, uint64_t now) noexcept;
    // The mouse left the window. SDL moves it to the window's edge right before that: then that move does not count.
    void Leave(bool lastMoveWasToTheEdge, uint64_t now) noexcept;
    // The mouse is another program's: a click ends, and wherever it is when it comes back, that is no movement.
    void Forget() noexcept;
    // True if the click is the hand's. The game must not get it as a controller's button then. A player who has no use
    // for the mouse's buttons otherwise can also bring the hand back with them.
    bool Press(Button button, Point place, bool alsoAController, uint64_t now) noexcept;
    void Release(Button button) noexcept;
    // The button's events stop here, for example because the window lost the keyboard.
    void Drop() noexcept;
    // No hand until the mouse is moved again.
    void SwitchOff() noexcept;

    struct Frame {
        bool pointing = false;
        Point place;
        // The mouse was used just now, so it counts at once, also right after a direction on the controller.
        bool first = false;
        bool ok = false;
        bool back = false;
    };
    // Once per frame in which a menu with buttons takes input. framesWithoutDirection: the game's own count. hasOwnHand:
    // the player's controller points at the screen itself, so the mouse only borrows the hand while it is used.
    Frame Menu(uint32_t menu, uint32_t framesWithoutDirection, bool hasOwnHand, uint64_t now) noexcept;
    // The same for a page without buttons, which only waits for A or B anywhere.
    Frame Page(uint64_t now) noexcept;
    // Where to draw the hand, also while one page follows another.
    std::optional<Point> Hand(uint64_t now) const noexcept;
    // The controller took the selection over, and the mouse lies still since.
    bool Resting() const noexcept;

private:
    enum class Mode : uint8_t {
        Off,    // the controller was used last: only moving the mouse brings the hand back
        On,
        Asleep, // not used for a while: a click is enough
    };
    struct Click {
        bool active = false;
        bool held = false;
        bool onPage = false;
        Button button = Button::Ok;
        Point place;
        int framesShown = 0;
        int framesGiven = 0;
    };

    bool Inside(uint64_t now) const noexcept;
    bool MovedAway() const noexcept;
    void Give(Frame& frame) noexcept;

    struct Mouse {
        bool known = false;
        Point place;
        Point start; // where it lay still before this movement
        Point last;  // the last place that was not only jitter
        uint64_t movedAt = 0;
        bool resting = false;
    };

    Mode mode_ = Mode::Off;
    Mouse mouse_;
    Mouse mouseBefore_;
    bool left_ = false;
    uint64_t leftAt_ = 0;
    uint64_t clickedAt_ = 0;

    bool menuSeen_ = false;
    uint32_t menu_ = 0;
    uint64_t menuAt_ = 0;
    bool pageSeen_ = false;
    uint64_t pageAt_ = 0;
    Click click_;
};

} // namespace MenuPointer
