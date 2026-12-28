#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FWindGrid.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

// The last grids of what solid things change of the wind, kept on the GPU so that each is copied there only once
struct FVulkanWindGrids final
{
    /** Two that the picture blends between, and two of the frame before */
    static constexpr int32 Count = 4;

    /** Each buffer, and the grid that it holds; null for none */
    TUniquePtr<FVulkanBuffer> Buffers[Count];
    TSharedPtr<const FWindGrid> Held[Count];
};
