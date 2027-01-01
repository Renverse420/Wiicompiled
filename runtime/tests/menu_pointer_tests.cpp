#include "menu_pointer_state.h"

#include <cmath>
#include <cstdio>
#include <string>

using MenuPointer::Button;
using MenuPointer::Point;
using MenuPointer::PointInPicture;
using MenuPointer::State;

namespace {

int g_failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) {
        std::printf("  FAIL: %s\n", what.c_str());
        ++g_failures;
    }
}

bool Near(float a, float b) {
    return std::abs(a - b) < 0.001f;
}

bool Is(const std::optional<Point>& point, float x, float y) {
    return point && Near(point->x, x) && Near(point->y, y);
}

constexpr uint32_t kMenuA = 0x80900000;
constexpr uint32_t kMenuB = 0x80A00000;

// A menu at 60 pictures a second that counts the frames since the last direction as the game does.
struct Run {
    State state;
    uint64_t now = 1000;
    uint32_t menu = kMenuA;
    uint32_t framesWithoutDirection = 0x80000000u;

    State::Frame Frame() {
        const State::Frame frame = state.Menu(menu, framesWithoutDirection, now);
        if (frame.first) {
            framesWithoutDirection = 0x80000000u;
        }
        ++framesWithoutDirection;
        now += 17;
        return frame;
    }
    State::Frame Frames(int count) {
        State::Frame frame;
        for (int i = 0; i < count; ++i) frame = Frame();
        return frame;
    }
    void Move(float x, float y) {
        state.Move({x, y}, now);
    }
    void Direction() {
        framesWithoutDirection = 0;
    }
    bool keyboardPlayer = true;
    bool Press(Button button, float x, float y) {
        return state.Press(button, {x, y}, keyboardPlayer, now);
    }
    // The hand is on and points at 100,100.
    void Wake() {
        Frame();
        Move(50, 50);
        Move(100, 100);
        Frame();
    }
};

void TestPicture() {
    Check(Is(PointInPicture({0, 0}, 1280, 720, 0), -1, -1), "the corner of a filled window");
    Check(Is(PointInPicture({1280, 720}, 1280, 720, 0), 1, 1), "the other corner of a filled window");
    Check(Is(PointInPicture({640, 360}, 1280, 720, 0), 0, 0), "the middle of a filled window");
    Check(Is(PointInPicture({1920, 540}, 2560, 1080, 0), 0.5f, 0), "a wide window that is filled");
    // 16:9 in 21:9: 1920 wide, 320 of black on both sides.
    Check(Is(PointInPicture({320, 0}, 2560, 1080, 16.0f / 9.0f), -1, -1), "the picture's corner between the bars");
    Check(Is(PointInPicture({1280, 540}, 2560, 1080, 16.0f / 9.0f), 0, 0), "the middle between the bars");
    Check(!PointInPicture({300, 540}, 2560, 1080, 16.0f / 9.0f), "the left bar is not in the picture");
    Check(!PointInPicture({2300, 540}, 2560, 1080, 16.0f / 9.0f), "the right bar is not in the picture");
    // 16:9 in 4:3: bars above and below.
    Check(Is(PointInPicture({0, 120}, 1280, 960, 16.0f / 9.0f), -1, -1), "the picture's corner below the bar");
    Check(!PointInPicture({640, 60}, 1280, 960, 16.0f / 9.0f), "the upper bar is not in the picture");
    Check(Is(PointInPicture({240, 0}, 1920, 1080, 4.0f / 3.0f), -1, -1), "4:3 in 16:9");
    Check(!PointInPicture({10, 10}, 0, 0, 0), "a window without a size");
}

void TestOnlyMovingWakesIt() {
    Run run;
    Check(!run.Frames(10).pointing, "a hand without a mouse");
    run.Move(100, 100);
    Check(!run.Frame().pointing, "the first place alone is no movement");
    run.Move(101, 100);
    Check(!run.Frame().pointing, "a push against the desk brought the hand");
    for (int i = 0; i < 20; ++i) {
        run.now += 600;
        run.Move(100.0f + i % 2, 100);
        Check(!run.Frame().pointing, "many small pushes brought the hand");
    }
    run.Move(140, 90);
    const State::Frame frame = run.Frame();
    Check(frame.pointing && frame.first && Is(frame.place, 140, 90), "moving the mouse did not bring the hand");
    Check(Is(run.state.Hand(run.now), 140, 90), "the hand is not drawn at the mouse");
    Check(run.Frame().pointing && !run.Frame().first, "the hand went away by itself");
}

void TestDirectionSwitchesItOff() {
    Run run;
    run.Wake();
    Check(!run.state.Resting(), "the mouse rests while it is used");
    run.Direction();
    Check(!run.Frame().pointing, "the hand stayed after a direction");
    Check(!run.state.Hand(run.now), "the hand is still drawn after a direction");
    Check(run.state.Resting(), "the mouse does not rest after a direction");
    Check(!run.Frames(200).pointing, "a mouse that lies still took the selection back");
    Check(!run.Press(Button::Ok, 100, 100), "a click after a direction is the player's own button");
    run.menu = kMenuB;
    run.framesWithoutDirection = 0x80000000u;
    Check(!run.Frames(5).pointing, "the next menu brought the hand back");
    run.Move(101, 100);
    Check(!run.state.Resting(), "a mouse that is moved does not rest");
    run.Move(110, 100);
    Check(run.Frame().pointing, "the mouse did not get the hand back");
}

void TestGamepadPlayerClicks() {
    Run run;
    run.keyboardPlayer = false;
    run.Frame();
    Check(run.Press(Button::Ok, 70, 80), "the click of a player with a gamepad is for the hand");
    Check(Is(run.Frame().place, 70, 80) && run.Frames(2).ok, "the click did not bring the hand");
    run.state.Release(Button::Ok);
    run.Direction();
    Check(!run.Frames(3).pointing, "the hand stayed after a direction");
    Check(run.Press(Button::Back, 70, 80) && run.Frames(3).back, "the click after a direction did not count");
}

void TestDirectionOfAnotherMenuDoesNotCount() {
    Run run;
    run.Wake();
    run.menu = kMenuB;
    run.Direction(); // left over from the last time this menu was there
    const State::Frame frame = run.Frame();
    Check(frame.pointing && frame.first, "an old direction switched the hand off");
    Check(run.Frames(5).pointing, "the hand did not stay in the next menu");
}

void TestSleepsAndWakesWithAClick() {
    Run run;
    run.Wake();
    Check(run.Frames(200).pointing, "asleep too soon");
    Check(!run.Frames(200).pointing, "still there after more than five seconds");
    Check(!run.state.Hand(run.now), "a sleeping hand is drawn");
    Check(run.Press(Button::Ok, 100, 100), "a click did not wake the hand");
    const State::Frame frame = run.Frame();
    Check(frame.pointing && frame.first && !frame.ok, "the hand is not at the click before the button");
    run.state.Release(Button::Ok);
    Check(run.Frames(200).pointing, "the hand went back to sleep right after the click");
}

void TestClickComesAfterTheHand() {
    Run run;
    run.Wake();
    Check(run.Press(Button::Ok, 300, 200), "the click is not the hand's");
    run.Move(500, 500); // the mouse goes on, the click stays where it was
    for (int i = 0; i < 2; ++i) {
        const State::Frame frame = run.Frame();
        Check(frame.pointing && Is(frame.place, 300, 200) && !frame.ok && !frame.back,
              "the menu has to see the hand without a button first");
        Check(Is(run.state.Hand(run.now), 300, 200), "the hand is drawn somewhere else than the click");
    }
    State::Frame frame = run.Frame();
    Check(frame.ok && !frame.back && Is(frame.place, 300, 200), "the button did not come at the place of the click");
    frame = run.Frame();
    Check(frame.ok && Is(frame.place, 500, 500), "a held button ended, or the hand did not follow the mouse again");
    Check(run.Press(Button::Back, 500, 500), "the other button became the player's own");
    run.state.Release(Button::Back);
    frame = run.Frame();
    Check(frame.ok && !frame.back, "the other button ended the click");
    run.state.Release(Button::Ok);
    Check(!run.Frame().ok, "the button went on after its release");
    Check(!run.Frames(10).ok, "a second click came out of one");
}

void TestQuickClicks() {
    Run run;
    run.Wake();
    for (const Button button : {Button::Ok, Button::Back}) {
        int ok = 0;
        int back = 0;
        Check(run.Press(button, 100, 100), "the click is not the hand's");
        run.state.Release(button); // both between two frames
        for (int i = 0; i < 20; ++i) {
            const State::Frame frame = run.Frame();
            ok += frame.ok;
            back += frame.back;
        }
        Check(ok == (button == Button::Ok ? 1 : 0) && back == (button == Button::Back ? 1 : 0),
              "a quick click has to be one frame of its button");
    }
    // Two in a row, as quick as a hand does it.
    int presses = 0;
    bool before = false;
    for (int i = 0; i < 40; ++i) {
        if (i == 0 || i == 10) run.Press(Button::Ok, 100, 100);
        if (i == 4 || i == 14) run.state.Release(Button::Ok);
        const bool ok = run.Frame().ok;
        presses += ok && !before;
        before = ok;
    }
    Check(presses == 2, "two clicks in a row were not two");
}

void TestClickDoesNotReachTheNextMenu() {
    Run run;
    run.Wake();
    run.Press(Button::Ok, 100, 100);
    run.Frames(4);
    run.menu = kMenuB; // the button is still held
    Check(!run.Frames(10).ok, "a held button went on in the next menu");
    run.state.Release(Button::Ok);
    Check(run.Press(Button::Ok, 100, 100), "no click in the next menu");
    Check(run.Frames(3).ok, "the click in the next menu did not come");
}

void TestOnlyWhereAMenuIs() {
    Run run;
    run.Wake();
    run.now += 150; // the page fades out
    Check(!run.Press(Button::Ok, 100, 100), "a click without a menu is the player's own button");
    Check(run.state.Hand(run.now).has_value(), "the hand went away between two pages");
    run.now += 4000; // the kart is loaded
    run.menu = kMenuB;
    Check(run.Frame().pointing, "the hand went away before the next menu");
    run.now += 11000; // a race begins
    Check(!run.state.Hand(run.now), "the hand is still drawn long after the menu");
    run.Move(200, 200);
    run.Move(300, 300);
    run.now += 60000;
    Check(!run.Frame().pointing, "after a race the mouse has to be moved first");
    Check(!run.Press(Button::Ok, 300, 300), "the button for driving became a click in the results");
    run.Move(305, 300);
    Check(run.Frame().pointing, "the hand did not come back after a race");
}

void TestLeavingTheWindow() {
    Run run;
    run.Wake();
    run.Move(100, 0); // where SDL puts it when it leaves
    run.state.Leave(true, run.now);
    const State::Frame left = run.Frame();
    Check(Is(left.place, 100, 100) && !left.first, "the move to the window's edge counted");
    run.now += 200;
    Check(!run.Frame().pointing && !run.state.Hand(run.now), "the hand stayed without the mouse");
    run.Move(120, 130);
    const State::Frame frame = run.Frame();
    Check(frame.pointing && Is(frame.place, 120, 130), "the hand did not come back with the mouse");
}

void TestDroppedAndSwitchedOff() {
    Run run;
    run.Wake();
    run.Press(Button::Ok, 100, 100);
    run.state.Drop();
    Check(!run.Frames(10).ok, "a click went on without its button");
    run.state.SwitchOff();
    Check(!run.Frame().pointing, "the hand was not switched off");
}

// "Press A": no buttons, so nothing to wait for, and no hand.
void TestPages() {
    Run run;
    Check(!run.Press(Button::Ok, 10, 10), "a click without a page");
    run.state.Page(run.now);
    Check(run.Press(Button::Ok, 10, 10), "a page did not take the click");
    Check(run.state.Page(run.now).ok, "the page did not get the button at once");
    Check(run.state.Page(run.now).ok, "a held button ended");
    run.state.Release(Button::Ok);
    Check(!run.state.Page(run.now).ok, "the button went on after its release");
    Check(run.Press(Button::Back, 10, 10), "a page did not take the other button");
    run.state.Release(Button::Back);
    Check(run.state.Page(run.now).back && !run.state.Page(run.now).back, "a quick click is one frame");
    run.Press(Button::Ok, 10, 10);
    Check(!run.Frames(5).ok, "a click on a page reached the next menu");
    run.state.Page(run.now); // a question over the menu
    run.Press(Button::Ok, 10, 10);
    Check(!run.Frames(5).ok, "a click on a page reached the menu below");
    run.now += 200;
    Check(!run.Press(Button::Ok, 10, 10), "a page that is gone took a click");
}

} // namespace

int main() {
    TestPicture();
    TestOnlyMovingWakesIt();
    TestDirectionSwitchesItOff();
    TestGamepadPlayerClicks();
    TestDirectionOfAnotherMenuDoesNotCount();
    TestSleepsAndWakesWithAClick();
    TestClickComesAfterTheHand();
    TestQuickClicks();
    TestClickDoesNotReachTheNextMenu();
    TestOnlyWhereAMenuIs();
    TestLeavingTheWindow();
    TestDroppedAndSwitchedOff();
    TestPages();
    if (g_failures == 0) {
        std::printf("menu pointer: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
