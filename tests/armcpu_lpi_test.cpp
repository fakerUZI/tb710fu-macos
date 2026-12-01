#include "../patches/armcpu/ArmGicLpi.h"
#include <atomic>
#include <cassert>
#include <thread>

static std::atomic<unsigned> firstCount, secondCount;
static void first(uint32_t id) { assert(id == 8192); ++firstCount; }
static void second(uint32_t id) { assert(id == 8192); ++secondCount; }

int main()
{
    using Kind = ArmGicIrqClass;
    for (uint32_t id = 0; id <= 0xffffff; ++id) {
        auto kind = armGicIrqClass(id);
        assert((kind == Kind::legacy) == (id <= 1019));
        assert((kind == Kind::special) == (id >= 1020 && id <= 1023));
        assert((kind == Kind::extendedOrReserved) == (id >= 1024 && id < 8192));
        assert((kind == Kind::lpi) == (id >= 8192));
    }
    ArmGicLpiDomain domain;
    assert(!domain.install(nullptr));
    domain.dispatch(8192);
    assert(firstCount == 0 && secondCount == 0);
    bool wonFirst, wonSecond;
    std::thread one([&] { wonFirst = domain.install(first); });
    std::thread two([&] { wonSecond = domain.install(second); });
    one.join();
    two.join();
    assert(wonFirst != wonSecond);
    assert(domain.install(wonFirst ? first : second));
    assert(!domain.install(wonFirst ? second : first));
    domain.dispatch(8192);
    assert(firstCount == unsigned(wonFirst) && secondCount == unsigned(wonSecond));
}
