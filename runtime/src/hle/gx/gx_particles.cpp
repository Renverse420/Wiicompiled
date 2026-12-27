// gx_particles.cpp - Tells the renderer which particle a quad belongs to
//
// The game calculates the corners of its particles itself, so nothing in a quad is the same in the next frame, and frame
// interpolation could not find it again. But nw4r::ef hands its particles out one by one, each right before it is drawn,
// through the four functions here, and a particle has a number that no other one gets while it exists.
#include "gx_internal.h"

#include <aurora/gfx.h>

namespace {
// nw4r::ef::ParticleManager: the ends of its list, and where its links are in a particle.
constexpr uint32_t kOldestOffset = 0x38;
constexpr uint32_t kYoungestOffset = 0x3C;
constexpr uint32_t kLinksOffset = 0x42;
// nw4r::ef::Particle. The number is that of its place in the pool, with how often that was used in the upper half.
constexpr uint32_t kNumberOffset = 0x8;
constexpr uint32_t kStateOffset = 0xC;
constexpr uint32_t kActive = 1;
// In a link: to the next older one, and to the next younger one.
constexpr uint32_t kOlder = 0;
constexpr uint32_t kYounger = 4;

uint32_t Follow(uint32_t manager, uint32_t particle, uint32_t direction) {
    return Memory::Read32(particle + Memory::Read16(manager + kLinksOffset) + direction);
}

// The first one from `particle` on that is to be drawn, or 0.
uint32_t HandOut(uint32_t manager, uint32_t particle, uint32_t direction) {
    while (particle != 0 && Memory::Read32(particle + kStateOffset) != kActive) {
        particle = Follow(manager, particle, direction);
    }
    if (aurora_get_frame_interpolation_fps() != 0) {
        const uint32_t number = particle != 0 ? Memory::Read32(particle + kNumberOffset) : 0;
        GxWorker::Run([number] { g_hleGxState.particle = number; });
    }
    return particle;
}
} // namespace

extern "C" uint32_t EF__GetFirstDrawParticle_EldersFirst_8003dee0(uint32_t manager) {
    return HandOut(manager, Memory::Read32(manager + kOldestOffset), kYounger);
}
PPC_NATIVE_OVERRIDE(8003DEE0, EF__GetFirstDrawParticle_EldersFirst_8003dee0, uint32_t, (uint32_t manager), (manager));

extern "C" uint32_t EF__GetFirstDrawParticle_YoungersFirst_8003df10(uint32_t manager) {
    return HandOut(manager, Memory::Read32(manager + kYoungestOffset), kOlder);
}
PPC_NATIVE_OVERRIDE(8003DF10, EF__GetFirstDrawParticle_YoungersFirst_8003df10, uint32_t, (uint32_t manager), (manager));

extern "C" uint32_t EF__GetNextDrawParticle_EldersFirst_8003df60(uint32_t manager, uint32_t particle) {
    return HandOut(manager, Follow(manager, particle, kYounger), kYounger);
}
PPC_NATIVE_OVERRIDE(8003DF60, EF__GetNextDrawParticle_EldersFirst_8003df60, uint32_t,
                    (uint32_t manager, uint32_t particle), (manager, particle));

extern "C" uint32_t EF__GetNextDrawParticle_YoungersFirst_8003df90(uint32_t manager, uint32_t particle) {
    return HandOut(manager, Follow(manager, particle, kOlder), kOlder);
}
PPC_NATIVE_OVERRIDE(8003DF90, EF__GetNextDrawParticle_YoungersFirst_8003df90, uint32_t,
                    (uint32_t manager, uint32_t particle), (manager, particle));
