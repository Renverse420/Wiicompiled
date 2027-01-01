#pragma once

#include <array>
#include <cstdint>

struct CpuContext {
    std::array<uint32_t, 32> gpr{};
};

#define REGISTER_NATIVE_WRAPPER_AS(...)
