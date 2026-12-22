#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

// Keep slot order stable for alpha blending. Each mask skips 32 dormant
// particles at a time without touching their positions, colours or lifetimes.
template<class T, std::size_t Capacity>
class ParticlePool {
    static_assert(Capacity > 0 && Capacity % 32 == 0);
    std::array<T, Capacity> slots{};
    std::array<std::uint32_t, Capacity/32> live{};
    std::size_t used = 0, next = 0;

    static unsigned firstBit(std::uint32_t bits) {
        // Only called for nonzero words. Both Vita GCC and Clang lower this
        // to a bit scan, with no per-slot loop.
        return __builtin_ctz(bits);
    }

public:
    void clear() {
        live.fill(0);
        used = next = 0;
    }

    bool empty() const { return used == 0; }

    // Explosions fill holes from the front. Trails continue around the ring.
    // The caller initialises the entire returned slot before the next visit.
    T* acquire(bool rotate = false) {
        if (used == Capacity) return nullptr;
        std::size_t word = rotate ? next / 32 : 0;
        auto free = ~live[word];
        if (rotate) free &= ~std::uint32_t{0} << (next % 32);
        while (!free) {
            word = (word + 1) % live.size();
            free = ~live[word];
        }
        const unsigned bit = firstBit(free);
        live[word] |= std::uint32_t{1} << bit;
        ++used;
        const auto index = word * 32 + bit;
        if (rotate) next = (index + 1) % Capacity;
        return &slots[index];
    }

    // A visitor may retire its current particle without moving other slots.
    void retire(T& particle) {
        const auto index = &particle - slots.data();
        live[index / 32] &= ~(std::uint32_t{1} << (index % 32));
        --used;
    }

    template<class Visit>
    void forEach(Visit visit) {
        if (empty()) return;
        for (std::size_t word = 0; word < live.size(); ++word) {
            for (auto bits = live[word]; bits; bits &= bits - 1)
                visit(slots[word * 32 + firstBit(bits)]);
        }
    }
};
