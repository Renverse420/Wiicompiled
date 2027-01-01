#pragma once

#include <bit>
#include <cstdint>
#include <stdexcept>
#include <vector>

// The first 24 MB, all zero at the start.
class Memory {
public:
    class AccessViolation : public std::runtime_error {
    public:
        using std::runtime_error::runtime_error;
    };

    static std::vector<uint8_t>& Bytes() {
        static std::vector<uint8_t> bytes(24u * 1024u * 1024u);
        return bytes;
    }
    static uint8_t Read8(uint32_t address) { return At(address); }
    static uint16_t Read16(uint32_t address) { return static_cast<uint16_t>(At(address) << 8 | At(address + 1)); }
    static uint32_t Read32(uint32_t address) { return static_cast<uint32_t>(Read16(address)) << 16 | Read16(address + 2); }
    static float ReadFloat32(uint32_t address) { return std::bit_cast<float>(Read32(address)); }
    static void Write8(uint32_t address, uint8_t value) { At(address) = value; }
    static void Write16(uint32_t address, uint16_t value) {
        At(address) = static_cast<uint8_t>(value >> 8);
        At(address + 1) = static_cast<uint8_t>(value);
    }
    static void Write32(uint32_t address, uint32_t value) {
        Write16(address, static_cast<uint16_t>(value >> 16));
        Write16(address + 2, static_cast<uint16_t>(value));
    }
    static void WriteFloat32(uint32_t address, double value) {
        Write32(address, std::bit_cast<uint32_t>(static_cast<float>(value)));
    }

private:
    static uint8_t& At(uint32_t address) {
        if (address - 0x80000000u >= Bytes().size()) {
            throw AccessViolation("not in the game's memory");
        }
        return Bytes()[address - 0x80000000u];
    }
};
