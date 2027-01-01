// menu_pointer.cpp - The mouse as the hand in the menus
//
// The game's menus know a pointer: a Wii Remote's. Two functions look at it, the one that finds the button under it and
// the one that draws the hand. Both ask only for a Wii Remote, so they get the mouse here, each in its own way, and
// nothing else in the game learns of it. Driving, motion and the other players' controllers stay as they are.
#include "menu_pointer.h"

#include "abi_bridge.h"
#include "aurora_events.h"
#include "guest_abi/guest_region.h"
#include "guest_function_imports.h"
#include "input_bindings.h"
#include "memory.h"
#include "menu_pointer_state.h"
#include "runtime_config.h"

#include <aurora/aurora.h>
#include <aurora/input.hpp>
#include <dolphin/pad.h>

#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <optional>

namespace MenuPointer {
namespace {

// Input::Manager: the Wii Remotes and the GameCube controllers as the game sees them, four of each.
const uint32_t kInputManager = MKW_GADDR(809BD70C);
constexpr uint32_t kWiiControllersOffset = 0x1720;
constexpr uint32_t kWiiControllerSize = 0x920;
constexpr uint32_t kGameCubeControllersOffset = 0x3BA0;
constexpr uint32_t kGameCubeControllerSize = 0xB0;
constexpr uint32_t kControllersOfAKind = 4;

// Input::Controller: what the menus get of it.
constexpr uint32_t kMenuButtonsOffset = 0x20;
constexpr uint32_t kPointerOffset = 0x38;  // -1 to 1 on the screen, y down
constexpr uint32_t kHorizonOffset = 0x40;  // the right side of the screen as the remote sees it: how the hand is turned
constexpr uint32_t kStateOffset = 0x4C;
constexpr uint8_t kPointsAtScreen = 0x40;
constexpr uint32_t kConnectedOffset = 0x50;
constexpr uint32_t kTypeOffset = 0x8DC; // a Wii Remote's
constexpr uint32_t kTypeNunchuk = 1;

// SectionMgr: the section, and which controller each player of it has. The fifth belongs to nobody yet.
const uint32_t kSectionMgr = MKW_GADDR(809C1E38);
constexpr uint32_t kPadsOffset = 0x38;
constexpr uint32_t kPadSize = 0x10;
constexpr uint32_t kPadIdOffset = 0x0;
constexpr uint32_t kPadActiveIdOffset = 0x4;
constexpr uint32_t kPadStatusOffset = 0x8;
constexpr uint32_t kPadHolderOffset = 0xC;
constexpr uint32_t kSlots = 5;
// Input::ControllerHolder: the real controller and its buttons as the menus read them.
constexpr uint32_t kHolderControllerOffset = 0x8;
constexpr uint32_t kHolderMenuButtonsOffset = 0x5C;
constexpr uint16_t kMenuOk = 0x1;
constexpr uint16_t kMenuBack = 0x2;
// Section: half of this is how far the pointer of a remote goes from the middle.
constexpr uint32_t kSectionPointerAreaOffset = 0x3F0;

// ManipulatorManager, and what ControlsManipulatorManager holds for each player.
constexpr uint32_t kManagerPlayersOffset = 0x4;
constexpr uint32_t kManagerLockedOffset = 0xC;
constexpr uint32_t kManagerSlotsOffset = 0x54;
constexpr uint32_t kManagerSlotSize = 0x5C;
constexpr uint32_t kSlotFramesOffset = 0x40; // since a direction was pressed or let go
constexpr uint32_t kSlotPointsOffset = 0x44;
constexpr uint32_t kSlotPointerOffset = 0x48; // from the middle of the screen, y up
constexpr uint32_t kFramesAtStart = 0x80000000u;

// DpdPointerControl, the hand of one Wii Remote, and the page with all four.
constexpr uint32_t kHandChannelOffset = 0x174;
constexpr uint32_t kHandPageOffset = 0x1C8;
constexpr uint32_t kHandPageMenuOffset = 0x7B4; // the manager of the page on top, none if that one has no pointer

const uint32_t kSceneManager = MKW_GADDR(80385FC8);
constexpr uint32_t kSceneOffset = 0x54;
constexpr uint32_t kSceneIdOffset = 0x18;
constexpr uint32_t kSceneRace = 2;

constexpr uint64_t kHandStaysMs = 1000;

State g_state;
bool g_mouseIsController = false; // the player of the hand has keyboard and mouse
std::atomic_bool g_enabled{RuntimeConfigFile::MousePointerEnabled()};
uint64_t g_handDrawnAt = 0;
bool g_handDrawn = false;

uint64_t Now() {
    return SDL_GetTicks();
}

bool Usable() {
    return g_enabled.load(std::memory_order_relaxed) && !InputBindings::InputBlocked();
}

// Without the keyboard the mouse is another program's, and only crosses the window on its way there.
bool HasFocus() {
    SDL_Window* window = aurora_get_window();
    return window != nullptr && (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
}

std::optional<Point> InPicture(Point place) {
    const AuroraWindowSize window = aurora_get_window_size();
    return PointInPicture(place, static_cast<float>(window.width), static_cast<float>(window.height), MkwPictureAspect());
}

// The player's controller holder, 0 while there is none.
uint32_t Holder(uint32_t slot) {
    const uint32_t manager = Memory::Read32(kSectionMgr);
    if (manager == 0 || Memory::Read32(manager) == 0) {
        return 0;
    }
    const uint32_t pad = manager + kPadsOffset + slot * kPadSize;
    if (Memory::Read32(pad + kPadStatusOffset) != 0 ||
        Memory::Read32(pad + kPadIdOffset) != Memory::Read32(pad + kPadActiveIdOffset)) {
        return 0;
    }
    return Memory::Read32(pad + kPadHolderOffset);
}

bool InRace() {
    const uint32_t manager = Memory::Read32(kSceneManager);
    const uint32_t scene = manager != 0 ? Memory::Read32(manager + kSceneOffset) : 0;
    return scene != 0 && Memory::Read32(scene + kSceneIdOffset) == kSceneRace;
}

bool HasKeyboard(uint32_t port) {
    uint32_t keyCount = 0;
    return PADGetKeyButtonBindings(port, &keyCount) != nullptr;
}

// Whose hand the mouse is: the player's with keyboard and mouse, otherwise the first player's, whatever they hold.
struct Player {
    uint32_t controller = 0;
    bool keyboard = false;
    std::array<uint32_t, kSlots> holders{}; // 0: not this player
};

Player FindPlayer() {
    std::array<uint32_t, kSlots> holders{};
    std::array<uint32_t, kSlots> controllers{};
    for (uint32_t slot = 0; slot < kSlots; ++slot) {
        holders[slot] = Holder(slot);
        controllers[slot] = holders[slot] != 0 ? Memory::Read32(holders[slot] + kHolderControllerOffset) : 0;
    }
    Player player;
    const uint32_t input = Memory::Read32(kInputManager);
    for (uint32_t port = 0; port < kControllersOfAKind && player.controller == 0; ++port) {
        const uint32_t controller = input + kGameCubeControllersOffset + port * kGameCubeControllerSize;
        if (HasKeyboard(port) && std::find(controllers.begin(), controllers.end(), controller) != controllers.end()) {
            player.controller = controller;
            player.keyboard = true;
        }
    }
    if (player.controller == 0) {
        const auto first = std::find_if(controllers.begin(), controllers.end(), [](uint32_t value) { return value != 0; });
        player.controller = first != controllers.end() ? *first : 0;
    }
    for (uint32_t slot = 0; slot < kSlots && player.controller != 0; ++slot) {
        player.holders[slot] = controllers[slot] == player.controller ? holders[slot] : 0;
    }
    return player;
}

// A Wii Remote that points at the screen: it has a hand of its own.
bool PointsAtScreen(uint32_t controller) {
    const uint32_t remotes = Memory::Read32(kInputManager) + kWiiControllersOffset;
    return controller - remotes < kControllersOfAKind * kWiiControllerSize &&
           (Memory::Read8(controller + kStateOffset) & kPointsAtScreen) != 0;
}

void PressMenuButtons(uint32_t address, const State::Frame& frame) {
    const uint16_t buttons = static_cast<uint16_t>((frame.ok ? kMenuOk : 0) | (frame.back ? kMenuBack : 0));
    if (buttons != 0) {
        Memory::Write16(address, static_cast<uint16_t>(Memory::Read16(address) | buttons));
    }
}

// The menu is about to look for the button under each player's pointer, and at their buttons.
void GiveToMenu(uint32_t menu) {
    if (!Usable()) {
        g_state.SwitchOff();
        return;
    }
    if (Memory::Read8(menu + kManagerLockedOffset) != 0) {
        return;
    }
    Player player = FindPlayer();
    if (player.controller == 0) {
        return;
    }
    g_mouseIsController = player.keyboard;
    // Some menus are only for the first player. The others' hands are there as well, and do nothing.
    const uint32_t players = Memory::Read32(menu + kManagerPlayersOffset);
    const uint32_t slots = menu + kManagerSlotsOffset;
    uint32_t framesWithoutDirection = kFramesAtStart;
    for (uint32_t slot = kSlots; slot-- > 0;) {
        if ((players >> slot & 1u) == 0) {
            player.holders[slot] = 0;
        } else if (player.holders[slot] != 0) {
            framesWithoutDirection = Memory::Read32(slots + slot * kManagerSlotSize + kSlotFramesOffset);
        }
    }
    const State::Frame frame = g_state.Menu(menu, framesWithoutDirection, PointsAtScreen(player.controller), Now());
    const std::optional<Point> inPicture = frame.pointing ? InPicture(frame.place) : std::nullopt;
    const MkwCanvas canvas = MkwShownCanvas(InRace());
    for (uint32_t slot = 0; slot < kSlots; ++slot) {
        if (player.holders[slot] == 0) {
            continue;
        }
        const uint32_t at = slots + slot * kManagerSlotSize;
        if (inPicture) {
            Memory::Write8(at + kSlotPointsOffset, 1);
            Memory::WriteFloat32(at + kSlotPointerOffset, inPicture->x * canvas.halfWidth);
            Memory::WriteFloat32(at + kSlotPointerOffset + 4, -inPicture->y * canvas.halfHeight);
            if (frame.first) {
                Memory::Write32(at + kSlotFramesOffset, kFramesAtStart);
            }
        }
        PressMenuButtons(player.holders[slot] + kHolderMenuButtonsOffset, frame);
    }
}

// A page that only waits for A or B.
void GiveToPage(uint32_t manager) {
    if (!Usable() || Memory::Read8(manager + kManagerLockedOffset) != 0 || InRace()) {
        return;
    }
    const Player player = FindPlayer();
    if (player.controller == 0) {
        return;
    }
    g_mouseIsController = player.keyboard;
    const State::Frame frame = g_state.Page(Now());
    for (const uint32_t holder : player.holders) {
        if (holder != 0) {
            PressMenuButtons(holder + kHolderMenuButtonsOffset, frame);
        }
    }
}

// The title waits for a controller with A pressed, and that one becomes the first player's. A click can only mean the
// one that is connected. With more of them nobody knows which one the player holds.
void GiveToTitle(uint32_t input, uint32_t slot) {
    if (!Usable() || slot != 0 || HasKeyboard(0) || HasKeyboard(1) || HasKeyboard(2) || HasKeyboard(3)) {
        return;
    }
    uint32_t connected = 0;
    uint32_t controller = 0;
    for (uint32_t i = 0; i < 2 * kControllersOfAKind; ++i) {
        const uint32_t candidate =
            input + (i < kControllersOfAKind
                         ? kWiiControllersOffset + i * kWiiControllerSize
                         : kGameCubeControllersOffset + (i - kControllersOfAKind) * kGameCubeControllerSize);
        if (Memory::Read8(candidate + kConnectedOffset) != 0) {
            controller = candidate;
            ++connected;
        }
    }
    if (connected == 1) {
        g_mouseIsController = false;
        PressMenuButtons(controller + kMenuButtonsOffset, g_state.Page(Now()));
    }
}

// For one call of the function that draws a hand, a Wii Remote is there that points at the mouse. It is one that nobody
// uses, or the player's own.
class RemoteForTheHand {
public:
    explicit RemoteForTheHand(uint32_t hand) noexcept {
        try {
            Lend(hand);
        } catch (const Memory::AccessViolation&) {
            TakeBack();
        }
    }
    ~RemoteForTheHand() {
        TakeBack();
    }
    RemoteForTheHand(const RemoteForTheHand&) = delete;
    RemoteForTheHand& operator=(const RemoteForTheHand&) = delete;

private:
    struct Word {
        uint32_t address;
        uint32_t value;
    };

    void Set(uint32_t address, uint32_t value) {
        words_[wordCount_++] = {address, Memory::Read32(address)};
        Memory::Write32(address, value);
    }
    void SetByte(uint32_t address, uint8_t value) {
        const uint32_t shift = (3u - (address & 3u)) * 8u;
        const uint32_t word = Memory::Read32(address & ~3u);
        Set(address & ~3u, (word & ~(0xFFu << shift)) | static_cast<uint32_t>(value) << shift);
    }
    void SetFloat(uint32_t address, float value) {
        Set(address, 0);
        Memory::WriteFloat32(address, value);
    }

    void Lend(uint32_t hand) {
        const std::optional<Point> place = Usable() ? g_state.Hand(Now()) : std::nullopt;
        const std::optional<Point> inPicture = place ? InPicture(*place) : std::nullopt;
        const uint32_t page = inPicture ? Memory::Read32(hand + kHandPageOffset) : 0;
        if (page == 0 || Memory::Read32(page + kHandPageMenuOffset) == 0) {
            return;
        }
        const Player player = FindPlayer();
        const uint32_t remotes = Memory::Read32(kInputManager) + kWiiControllersOffset;
        std::optional<uint32_t> channel;
        for (uint32_t i = 0; i < kControllersOfAKind; ++i) {
            const uint32_t remote = remotes + i * kWiiControllerSize;
            if (remote == player.controller) {
                channel = i;
            } else if (!channel && Memory::Read8(remote + kConnectedOffset) == 0) {
                channel = i;
            }
        }
        if (player.controller == 0 || !channel || Memory::Read8(hand + kHandChannelOffset) != *channel) {
            return;
        }
        const uint32_t remote = remotes + *channel * kWiiControllerSize;
        const uint32_t area = Memory::Read32(Memory::Read32(kSectionMgr)) + kSectionPointerAreaOffset;
        const MkwCanvas canvas = MkwShownCanvas(InRace());
        SetFloat(remote + kPointerOffset, inPicture->x * canvas.halfWidth * 2.0f / Memory::ReadFloat32(area));
        SetFloat(remote + kPointerOffset + 4, inPicture->y * canvas.halfHeight * 2.0f / Memory::ReadFloat32(area + 4));
        SetFloat(remote + kHorizonOffset, 1.0f);
        SetFloat(remote + kHorizonOffset + 4, 0.0f);
        SetByte(remote + kStateOffset, Memory::Read8(remote + kStateOffset) | kPointsAtScreen);
        SetByte(remote + kConnectedOffset, 1);
        Set(remote + kTypeOffset, kTypeNunchuk);
        for (const uint32_t holder : player.holders) { // the hand has the color of the player with this remote
            if (holder != 0) {
                Set(holder + kHolderControllerOffset, remote);
            }
        }
        g_handDrawn = true;
        g_handDrawnAt = Now();
    }

    void TakeBack() noexcept {
        try {
            while (wordCount_ != 0) {
                const Word& word = words_[--wordCount_];
                Memory::Write32(word.address, word.value);
            }
        } catch (const Memory::AccessViolation&) {
            wordCount_ = 0;
        }
    }

    std::array<Word, 7 + kSlots> words_{};
    size_t wordCount_ = 0;
};

// The buttons come this way, so that a click on a menu is not also a button of the player's controller. For a player
// with a gamepad they go on: another one with keyboard and mouse may be about to join with them.
aurora::input::EventResult OnInput(const aurora::input::InputEvent& event, void*) {
    using namespace aurora::input;
    if (event.source.kind != InputSource::Kind::Mouse) {
        return EventResult::Pass;
    }
    if (event.payload.is<InputEvent::Cancelled>()) {
        g_state.Drop();
        return EventResult::Pass;
    }
    const auto* pointer = event.payload.get_if<InputEvent::PointerChanged>();
    if (pointer == nullptr || (pointer->button != SDL_BUTTON_LEFT && pointer->button != SDL_BUTTON_RIGHT)) {
        return EventResult::Pass;
    }
    const Button button = pointer->button == SDL_BUTTON_LEFT ? Button::Ok : Button::Back;
    const Point place{pointer->position.x, pointer->position.y};
    if (pointer->phase == InputEvent::PointerChanged::Phase::Up) {
        g_state.Release(button);
    } else if (pointer->phase == InputEvent::PointerChanged::Phase::Down && Usable() && HasFocus() && InPicture(place) &&
               g_state.Press(button, place, g_mouseIsController, Now())) {
        return g_mouseIsController ? EventResult::Consume : EventResult::Pass;
    }
    return EventResult::Pass;
}

} // namespace

void Initialize() noexcept {
    static const aurora::input::LayerId layer = aurora::input::register_layer({
        .label = "menu pointer",
        .priority = aurora::input::kGameLayerPriority + 50,
        .onEvent = OnInput,
    });
    (void)layer;
}

void HandleEvents(const AuroraEvent* events) noexcept {
    if (events == nullptr) {
        return;
    }
    const bool hasFocus = HasFocus();
    bool movedBefore = false;
    for (const AuroraEvent* event = events; event->type != AURORA_NONE; ++event) {
        bool moved = false;
        if (event->type == AURORA_SDL_EVENT) {
            const SDL_Event& sdl = event->sdl;
            const bool motion = sdl.type == SDL_EVENT_MOUSE_MOTION && sdl.motion.which != SDL_TOUCH_MOUSEID;
            if (sdl.type == SDL_EVENT_WINDOW_FOCUS_LOST || (motion && !hasFocus)) {
                g_state.Forget();
            } else if (motion) {
                g_state.Move({sdl.motion.x, sdl.motion.y}, Now());
                moved = true;
            } else if (sdl.type == SDL_EVENT_WINDOW_MOUSE_LEAVE) {
                g_state.Leave(movedBefore, Now());
            }
        }
        movedBefore = moved;
    }
}

bool Enabled() noexcept {
    return g_enabled.load(std::memory_order_relaxed);
}

void SetEnabled(bool enabled) noexcept {
    g_enabled.store(enabled, std::memory_order_relaxed);
    RuntimeConfigFile::SetMousePointerEnabled(enabled);
}

bool HidesCursor() noexcept {
    if (!Usable()) {
        return false;
    }
    if (g_state.Resting()) {
        return true;
    }
    const bool drawn = g_handDrawn && Now() - g_handDrawnAt <= kHandStaysMs;
    const std::optional<Point> place = drawn ? g_state.Hand(Now()) : std::nullopt;
    return place && InPicture(*place);
}

} // namespace MenuPointer

// ControlsManipulatorManager::CheckActions: buttons under the pointers, then the players' buttons. Only ever called for
// the page on top, and only while that one takes input.
extern "C" void ControlsManipulatorManager_CheckActions_805f0e94(CpuContext* ctx) {
    try {
        MenuPointer::GiveToMenu(ctx->gpr[3]);
    } catch (const Memory::AccessViolation&) {
    }
    MKW_GUEST_NEXT(805F0E94)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x805F0E94, ControlsManipulatorManager_CheckActions_805f0e94,
                           "ControlsManipulatorManager_CheckActions_805f0e94");

// PageManipulatorManager::CheckActions: the same for a page without buttons.
extern "C" void PageManipulatorManager_CheckActions_805ef43c(CpuContext* ctx) {
    try {
        MenuPointer::GiveToPage(ctx->gpr[3]);
    } catch (const Memory::AccessViolation&) {
    }
    MKW_GUEST_NEXT(805EF43C)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x805EF43C, PageManipulatorManager_CheckActions_805ef43c,
                           "PageManipulatorManager_CheckActions_805ef43c");

// Input::Manager::TrySetController: looks for the controller of a player who has none.
extern "C" void InputManager_TrySetController_80523ebc(CpuContext* ctx) {
    try {
        MenuPointer::GiveToTitle(ctx->gpr[3], ctx->gpr[4]);
    } catch (const Memory::AccessViolation&) {
    }
    MKW_GUEST_NEXT(80523EBC)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80523EBC, InputManager_TrySetController_80523ebc, "InputManager_TrySetController_80523ebc");

// DpdPointerControl::OnUpdate: one of the four hands.
extern "C" void DpdPointerControl_OnUpdate_805c8ebc(CpuContext* ctx) {
    const MenuPointer::RemoteForTheHand remote(ctx->gpr[3]);
    MKW_GUEST_NEXT(805C8EBC)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x805C8EBC, DpdPointerControl_OnUpdate_805c8ebc, "DpdPointerControl_OnUpdate_805c8ebc");
