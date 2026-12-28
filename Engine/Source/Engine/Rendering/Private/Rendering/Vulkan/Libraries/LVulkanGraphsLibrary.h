#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// Works out the light of the pixels that show materials made of nodes. They are sorted by the material's shader first, so
// each shader runs once for each of its pixels and for no other
class LVulkanGraphsLibrary final
{
public: // Functions
    LVulkanGraphsLibrary() = delete;

    /** Whether a material made of nodes may show in Pass, which draws into the visibility buffer */
    [[nodiscard]] static bool IsUsed(const FVulkanScenePass& Pass);

    /** Makes room for the pixels of the view of Pass */
    static void Reserve(FVulkanScenePass& Pass);

    /** Works out the light of all such pixels. Constants are those of the pass that then shows it; it gets what that pass needs */
    static void Record(FVulkanScenePass& Pass, struct FMeshConstants& Constants, bool bLit);

private: // Functions
    /** Runs the step Pipeline over Size groups of 8 by 8 pixels, after the step before it */
    static void RunStep(FVulkanScenePass& Pass, const struct FMeshConstants& Constants, EScenePipeline Pipeline, VkExtent2D Size);
};
