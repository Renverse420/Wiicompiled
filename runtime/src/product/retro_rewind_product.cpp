#include "runtime_product.h"

// The mod's name: the build option of the same name.
#ifndef MKW_MOD_NAME
#define MKW_MOD_NAME "Retro Rewind"
#endif

namespace RuntimeProduct {

const Descriptor& Active() noexcept {
    static constexpr Descriptor descriptor{
        Kind::RetroRewind,
        MKW_MOD_NAME,
    };
    return descriptor;
}

} // namespace RuntimeProduct
