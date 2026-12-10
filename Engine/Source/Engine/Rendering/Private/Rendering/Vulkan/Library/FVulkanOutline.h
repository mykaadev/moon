#pragma once

#include "CoreMinimal.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// The line a tool draws around the meshes it outlines, such as the selection: their full-detail
// runs drawn into a small mask of their own that marks where the scene shows them, then one pass
// over the scene that draws the line just outside the mask's edge, fainter where the scene covers
// the mesh. A view that outlines nothing records neither pass
//
//     FVulkanOutline::RecordMask(Pass, Instances);
//     // ... inside the target's rendering ...
//     FVulkanOutline::Draw(Pass);
class FVulkanOutline final
{
public: // Functions
    FVulkanOutline() = delete;

    /** Draws the outlined meshes of Instances into the view's mask, after the scene's depth is drawn; makes the mask
     *  the first time. Nothing when the scene outlines nothing */
    static void RecordMask(FVulkanScenePass& Pass, const class MInstanceScene& Instances);

    /** Draws the outline over the scene's part of the target. Recorded inside the target's rendering, after
     *  RecordMask; nothing when the scene outlines nothing */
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
