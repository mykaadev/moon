#include "Rendering/Vulkan/Library/FVulkanCulling.h"

#include <doctest/doctest.h>

TEST_CASE("A depth pyramid halves the view, rounded up, down to one texel, its levels one after another")
{
    const VkExtent2D Size{100, 60};
    const VkExtent2D First = FVulkanCulling::GetPyramidLevelSize(Size, 0);
    CHECK(First.width == 50);
    CHECK(First.height == 30);
    const VkExtent2D Odd = FVulkanCulling::GetPyramidLevelSize(Size, 2);
    CHECK(Odd.width == 13);
    CHECK(Odd.height == 8);

    uint32 LevelCount = 0;
    uint32 Starts[MaxPyramidLevels];
    const uint32 Floats = FVulkanCulling::GetPyramidLevels(Size, LevelCount, Starts);
    CHECK(LevelCount == 7);
    const uint32 Expected[] = {0, 1500, 1875, 1979, 2007, 2015, 2017};
    for (uint32 Level = 0; Level < LevelCount; ++Level)
    {
        CHECK(Starts[Level] == Expected[Level]);
    }
    CHECK(Floats == 2018);
    CHECK(Starts[MaxPyramidLevels - 1] == Floats);
}
