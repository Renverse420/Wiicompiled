// The mouse in the game's memory: whose hand it is, what a click presses, and who keeps their own.
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

namespace {
uint64_t g_now = 1000;
bool g_focus = true;
int g_keyboardPort = -1;

Uint64 TestTicks() {
    return g_now;
}
SDL_WindowFlags TestWindowFlags(SDL_Window*) {
    return g_focus ? SDL_WINDOW_INPUT_FOCUS : 0;
}
} // namespace

#define SDL_GetTicks TestTicks
#define SDL_GetWindowFlags TestWindowFlags
#include "../src/menu_pointer.cpp"
#undef SDL_GetTicks
#undef SDL_GetWindowFlags

SDL_Window* aurora_get_window() {
    return reinterpret_cast<SDL_Window*>(static_cast<uintptr_t>(1));
}
AuroraWindowSize aurora_get_window_size() {
    AuroraWindowSize size{};
    size.width = 800;
    size.height = 600;
    return size;
}
PADKeyButtonBinding* PADGetKeyButtonBindings(u32 port, u32*) {
    static PADKeyButtonBinding bindings[1]{};
    return static_cast<int>(port) == g_keyboardPort ? bindings : nullptr;
}
float MkwPictureAspect() {
    return 0.0f;
}
MkwCanvas MkwShownCanvas(bool) {
    return {400.0f, 300.0f}; // so that a point of the window is a unit in the game
}
namespace InputBindings {
bool InputBlocked() noexcept {
    return false;
}
} // namespace InputBindings
namespace aurora::input {
LayerId register_layer(const LayerDescriptor&) {
    return 1;
}
} // namespace aurora::input

using namespace aurora::input;

namespace {

int g_failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) {
        std::printf("  FAIL: %s\n", what.c_str());
        ++g_failures;
    }
}

constexpr uint32_t kInput = 0x80300000;
constexpr uint32_t kSections = 0x80310000;
constexpr uint32_t kSection = 0x80311000;
constexpr uint32_t kHolders = 0x80312000;
constexpr uint32_t kMenu = 0x80313000;
constexpr uint32_t kPage = 0x80314000;
constexpr uint32_t kScenes = 0x80315000;
constexpr uint32_t kScene = 0x80316000;
constexpr uint32_t kHand = 0x80317000;
constexpr uint32_t kHandPage = 0x80318000;

uint32_t WiiRemote(uint32_t i) {
    return kInput + 0x1720 + i * 0x920;
}
uint32_t GameCube(uint32_t i) {
    return kInput + 0x3BA0 + i * 0xB0;
}
uint32_t Holder(uint32_t slot) {
    return kHolders + slot * 0x100;
}
uint32_t MenuSlot(uint32_t slot) {
    return kMenu + 0x54 + slot * 0x5C;
}
void Connect(uint32_t controller) {
    Memory::Write8(controller + 0x50, 1);
}
void Join(uint32_t slot, uint32_t controller) {
    Connect(controller);
    Memory::Write32(kSections + 0x38 + slot * 0x10 + 0xC, Holder(slot));
    Memory::Write32(Holder(slot) + 0x8, controller);
    Memory::Write32(kMenu + 0x4, Memory::Read32(kMenu + 0x4) | 1u << slot);
}

// Nobody has a controller, a menu is there, and the mouse was never used.
void NewGame() {
    std::fill(Memory::Bytes().begin(), Memory::Bytes().end(), uint8_t{0});
    Memory::Write32(0x809BD70C, kInput);
    Memory::Write32(0x809C1E38, kSections);
    Memory::Write32(kSections, kSection);
    Memory::WriteFloat32(kSection + 0x3F0, 800);
    Memory::WriteFloat32(kSection + 0x3F4, 600);
    Memory::Write32(0x80385FC8, kScenes);
    Memory::Write32(kScenes + 0x54, kScene);
    Memory::Write32(kScene + 0x18, 1);
    MenuPointer::g_state = {};
    MenuPointer::g_mouseIsController = false;
    g_now += 60000;
    g_focus = true;
    g_keyboardPort = -1;
}

// What the game's own function found when it was called.
struct Seen {
    uint32_t function = 0;
    uint16_t buttons[5]{};
    bool points = false;
    float x = 0;
    float y = 0;
    uint32_t handsController = 0;
    float handX = 0;
    float handY = 0;
} g_seen;

uint16_t Frame(void (*function)(CpuContext*), uint32_t object, uint32_t slot = 0) {
    for (uint32_t i = 0; i < 5; ++i) Memory::Write16(Holder(i) + 0x5C, 0);
    for (uint32_t i = 0; i < 4; ++i) {
        Memory::Write16(WiiRemote(i) + 0x20, 0);
        Memory::Write16(GameCube(i) + 0x20, 0);
        // What the remotes point at themselves.
        Memory::Write8(MenuSlot(i) + 0x44, (Memory::Read8(WiiRemote(i) + 0x4C) & 0x40) != 0);
        Memory::WriteFloat32(MenuSlot(i) + 0x48, 11);
        Memory::WriteFloat32(MenuSlot(i) + 0x4C, 22);
        Memory::Write32(MenuSlot(i) + 0x40, Memory::Read32(MenuSlot(i) + 0x40) + 1);
    }
    CpuContext ctx;
    ctx.gpr[3] = object;
    ctx.gpr[4] = slot;
    g_seen = {};
    function(&ctx);
    g_now += 17;
    return g_seen.buttons[0];
}
uint16_t MenuFrame() {
    return Frame(ControlsManipulatorManager_CheckActions_805f0e94, kMenu);
}
uint16_t PageFrame() {
    return Frame(PageManipulatorManager_CheckActions_805ef43c, kPage);
}
// The buttons of all controllers together.
uint16_t TitleFrame() {
    Frame(InputManager_TrySetController_80523ebc, kInput);
    uint16_t buttons = 0;
    for (uint32_t i = 0; i < 4; ++i) {
        buttons |= Memory::Read16(WiiRemote(i) + 0x20) | Memory::Read16(GameCube(i) + 0x20);
    }
    return buttons;
}

SDL_Event Motion(float x, float y) {
    SDL_Event event{};
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.which = 1;
    event.motion.x = x;
    event.motion.y = y;
    return event;
}
SDL_Event Window(SDL_EventType type) {
    SDL_Event event{};
    event.type = type;
    return event;
}
void Events(std::initializer_list<SDL_Event> events) {
    std::vector<AuroraEvent> list;
    for (const SDL_Event& event : events) {
        list.emplace_back();
        list.back().type = AURORA_SDL_EVENT;
        list.back().sdl = event;
    }
    list.emplace_back();
    list.back().type = AURORA_NONE;
    MenuPointer::HandleEvents(list.data());
}
// True if the click stops here, and so is no button of the player's controller.
bool Down(uint8_t button, float x = 400, float y = 300) {
    return MenuPointer::OnInput({.source = {.kind = InputSource::Kind::Mouse},
                                 .payload = InputEvent::PointerChanged{.phase = InputEvent::PointerChanged::Phase::Down,
                                                                       .position = {x, y},
                                                                       .button = button}},
                                nullptr) == EventResult::Consume;
}
void Up(uint8_t button) {
    MenuPointer::OnInput({.source = {.kind = InputSource::Kind::Mouse},
                          .payload = InputEvent::PointerChanged{.phase = InputEvent::PointerChanged::Phase::Up, .button = button}},
                         nullptr);
}
constexpr uint8_t kLeft = SDL_BUTTON_LEFT;
constexpr uint8_t kRight = SDL_BUTTON_RIGHT;
constexpr uint16_t kOk = 1;
constexpr uint16_t kBack = 2;

void TestMenu() {
    NewGame();
    Join(0, GameCube(0));
    g_keyboardPort = 0;
    MenuFrame();
    Check(!g_seen.points && !Down(kLeft), "without a movement the button is the player's own");
    Events({Motion(400, 300), Motion(500, 200)});
    MenuFrame();
    Check(g_seen.function == 0x805F0E94 && g_seen.points && g_seen.x == 100 && g_seen.y == 100,
          "the menu has to see the mouse, with up as up");
    Check(Down(kLeft, 500, 200), "the click is a button of the keyboard's controller as well");
    MenuFrame();
    MenuFrame();
    Check(MenuFrame() == kOk, "the left button is not A");
    Up(kLeft);
    MenuFrame();
    Check(Down(kRight, 500, 200), "the right button is a button of the keyboard's controller as well");
    MenuFrame();
    MenuFrame();
    Check(MenuFrame() == kBack, "the right button is not B");
    Up(kRight);

    NewGame();
    Join(0, GameCube(2));
    MenuFrame();
    Check(!Down(kLeft, 500, 200), "beside a gamepad the click goes on, for a player who wants to join with it");
    MenuFrame();
    MenuFrame();
    Check(MenuFrame() == kOk, "the left button is not A beside a gamepad");
}

void TestPages() {
    for (const bool keyboard : {true, false}) {
        NewGame();
        Join(0, GameCube(0));
        g_keyboardPort = keyboard ? 0 : -1;
        const std::string who = keyboard ? " (keyboard and mouse)" : " (gamepad)";
        PageFrame();
        Check(Down(kLeft) == keyboard, "the click counts twice on a page, or nowhere" + who);
        Check(PageFrame() == kOk, "the left button is not A on a page" + who);
        Up(kLeft);
        Check(PageFrame() == 0, "the button went on after its release" + who);
        Check(Down(kRight) == keyboard, "the right button is the controller's own on a page" + who);
        Check(PageFrame() == kBack && g_seen.function == 0x805EF43C, "the right button is not B on a page" + who);
        Up(kRight);
        PageFrame();
        Memory::Write32(kScene + 0x18, 2);
        g_now += 1000;
        PageFrame();
        Check(!Down(kLeft) && PageFrame() == 0, "in a race the mouse's buttons are the player's" + who);
        Up(kLeft);
    }
}

void TestTitle() {
    for (const uint32_t controller : {GameCube(1), WiiRemote(2)}) {
        NewGame();
        TitleFrame();
        Check(!Down(kLeft) && TitleFrame() == 0, "a click without a controller");
        Up(kLeft);
        Connect(controller);
        TitleFrame();
        Down(kLeft);
        Check(TitleFrame() == kOk && Memory::Read16(controller + 0x20) == kOk, "the click is not the only controller's A");
        Up(kLeft);
        TitleFrame();
        Connect(GameCube(3));
        TitleFrame();
        Down(kLeft);
        Check(TitleFrame() == 0, "nobody knows which of the two controllers the player holds");
        Up(kLeft);
    }
    NewGame();
    Connect(GameCube(0));
    g_keyboardPort = 0;
    TitleFrame();
    Check(!Down(kLeft) && TitleFrame() == 0, "with keyboard and mouse the button is the player's own A there");
}

void TestWiiRemote() {
    NewGame();
    Join(0, WiiRemote(0));
    Memory::Write8(WiiRemote(0) + 0x4C, 0x40);
    MenuFrame();
    Events({Motion(400, 300), Motion(404, 300)});
    MenuFrame();
    Check(g_seen.points && g_seen.x == 11 && g_seen.y == 22, "a bump took the remote's pointer away");
    Events({Motion(500, 300)});
    MenuFrame();
    Check(g_seen.points && g_seen.x == 100, "the mouse can't be used beside a Wii Remote");
    g_now += 250;
    MenuFrame();
    Check(g_seen.x == 100, "the hand went back while the mouse was still used");
    g_now += 100;
    MenuFrame();
    Check(g_seen.points && g_seen.x == 11 && g_seen.y == 22, "the remote did not get its pointer back");
    Memory::Write8(WiiRemote(0) + 0x4C, 0); // it lies on the table
    Events({Motion(600, 300)});
    MenuFrame();
    g_now += 2000;
    MenuFrame();
    Check(g_seen.points && g_seen.x == 200, "a remote that points nowhere took the mouse's hand away");

    NewGame();
    Join(0, GameCube(1));
    Memory::Write8(GameCube(1) + 0x4C, 0x40); // means something else there
    MenuFrame();
    Events({Motion(400, 300), Motion(500, 300)});
    MenuFrame();
    g_now += 2000;
    MenuFrame();
    Check(g_seen.points && g_seen.x == 100, "a GameCube controller is taken for a Wii Remote");
}

void TestFocus() {
    NewGame();
    Join(0, GameCube(0));
    MenuFrame();
    g_focus = false;
    Events({Motion(400, 300), Motion(500, 300), Motion(600, 300)});
    MenuFrame();
    Check(!g_seen.points, "a mouse on its way to another program moved the selection");
    Down(kRight);
    MenuFrame();
    MenuFrame();
    Check(!g_seen.points && MenuFrame() == 0, "a click on a window in the background was the game's");
    Up(kRight);
    g_focus = true;
    Events({Motion(100, 100)}); // SDL says where the mouse is as soon as the window has the keyboard
    MenuFrame();
    Check(!g_seen.points, "where the mouse was in between is no movement");
    Events({Motion(120, 100)});
    MenuFrame();
    Check(g_seen.points, "the mouse does not work any more after another program had it");
    // Both between two frames.
    Memory::Write32(MenuSlot(0) + 0x40, 0);
    MenuFrame();
    Check(!g_seen.points, "the hand stayed after a direction");
    Events({Window(SDL_EVENT_WINDOW_FOCUS_LOST), Window(SDL_EVENT_WINDOW_FOCUS_GAINED), Motion(700, 500)});
    MenuFrame();
    Check(!g_seen.points, "a short look at another program moved the selection");
}

// The function that draws the hand sees a Wii Remote, and nobody else does afterwards.
void TestHand() {
    NewGame();
    Join(0, GameCube(0));
    Connect(WiiRemote(0)); // somebody else's
    Memory::Write8(kHand + 0x174, 1);
    Memory::Write32(kHand + 0x1C8, kHandPage);
    Memory::Write32(kHandPage + 0x7B4, kMenu);
    MenuFrame();
    Frame(DpdPointerControl_OnUpdate_805c8ebc, kHand);
    Check(g_seen.function == 0x805C8EBC && g_seen.handsController == GameCube(0), "a hand without the mouse");
    Events({Motion(400, 300), Motion(600, 450)});
    MenuFrame();
    const std::vector<uint8_t> before = Memory::Bytes();
    CpuContext ctx;
    ctx.gpr[3] = kHand;
    DpdPointerControl_OnUpdate_805c8ebc(&ctx);
    Check(g_seen.handsController == WiiRemote(1) && g_seen.handX == 0.5f && g_seen.handY == 0.5f,
          "the hand is not where the mouse is, or not at the free remote");
    Check(Memory::Bytes() == before, "the remote for the hand is still there afterwards");
    Memory::Write8(kHand + 0x174, 2);
    Frame(DpdPointerControl_OnUpdate_805c8ebc, kHand);
    Check(g_seen.handsController == GameCube(0), "there is more than one hand for the mouse");
}

} // namespace

void CallTheGame(uint32_t address, CpuContext*) {
    g_seen.function = address;
    for (uint32_t i = 0; i < 5; ++i) g_seen.buttons[i] = Memory::Read16(Holder(i) + 0x5C);
    g_seen.points = Memory::Read8(MenuSlot(0) + 0x44) != 0;
    g_seen.x = Memory::ReadFloat32(MenuSlot(0) + 0x48);
    g_seen.y = Memory::ReadFloat32(MenuSlot(0) + 0x4C);
    g_seen.handsController = Memory::Read32(Holder(0) + 0x8);
    if (g_seen.handsController != 0) {
        g_seen.handX = Memory::ReadFloat32(g_seen.handsController + 0x38);
        g_seen.handY = Memory::ReadFloat32(g_seen.handsController + 0x3C);
    }
}

int main() {
    MenuPointer::Initialize();
    TestMenu();
    TestPages();
    TestTitle();
    TestWiiRemote();
    TestFocus();
    TestHand();
    if (g_failures == 0) {
        std::printf("menu pointer in the game: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
