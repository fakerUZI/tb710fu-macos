#pragma once
#include <stdint.h>

// The built-in ITS owner installs one image-lifetime handler before enabling LPIs.
// It resolves only events allocated to its devices. Called in primary IRQ context.
using ArmGicLpiHandler = void (*)(uint32_t);
extern "C" bool armcpu_install_lpi_handler(ArmGicLpiHandler handler);

enum class ArmGicIrqClass { legacy, special, extendedOrReserved, lpi };

static constexpr ArmGicIrqClass armGicIrqClass(uint32_t id)
{
    if (id < 1020) return ArmGicIrqClass::legacy;
    if (id < 1024) return ArmGicIrqClass::special;
    if (id < 8192) return ArmGicIrqClass::extendedOrReserved;
    return ArmGicIrqClass::lpi;
}

class ArmGicLpiDomain {
    ArmGicLpiHandler handler = nullptr;
public:
    bool install(ArmGicLpiHandler candidate)
    {
        if (!candidate) return false;
        ArmGicLpiHandler expected = nullptr;
        return __atomic_compare_exchange_n(&handler, &expected, candidate, false,
                                           __ATOMIC_RELEASE, __ATOMIC_RELAXED) || expected == candidate;
    }
    void dispatch(uint32_t intid) const
    {
        const auto deliver = __atomic_load_n(&handler, __ATOMIC_ACQUIRE);
        if (deliver) deliver(intid);
    }
};
