#pragma once

#include "CoreMinimal.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// The line a tool draws around outlined meshes; a view that outlines nothing records no pass
class FVulkanOutline final
{
public: // Functions
    FVulkanOutline() = delete;

    /** Draws the outlined meshes into the view's mask, after the scene's depth */
    static void RecordMask(FVulkanScenePass& Pass, const class MInstanceScene& Instances);

    /** Draws the outline over the scene's part of the target, after RecordMask */
    static void Draw(FVulkanScenePass& Pass);

private:
    /** True when the scene outlines something and its mask was drawn */
    [[nodiscard]] static bool IsDrawn(const FVulkanScenePass& Pass);

    /** The sections of Instances to outline: those at full detail whose primitive's number Ids holds */
    [[nodiscard]] static TArray<int32> FindSections(const class MInstanceScene& Instances, TArrayView<const uint32> Ids);

    /** Records the draws of Sections into the bound mask as the outline Group, 0 for the full one */
    static void DrawSections(
        FVulkanScenePass& Pass, const class MInstanceScene& Instances, TArrayView<const int32> Sections, uint32 Group);
};
