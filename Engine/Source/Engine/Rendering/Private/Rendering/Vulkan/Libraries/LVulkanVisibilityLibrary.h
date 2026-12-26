#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Objects/MInstanceScene.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// The visibility buffer: meshes write which triangle each pixel shows, and one pass then lights each pixel once
class LVulkanVisibilityLibrary final
{
public: // Functions
    LVulkanVisibilityLibrary() = delete;

    /** True when the meshes of Pass write what each pixel shows first; else they are lit as they are drawn */
    [[nodiscard]] static bool IsUsed(const FVulkanScenePass& Pass);

    /** Makes the visibility buffer of Pass when it needs one and has none */
    static void Reserve(FVulkanScenePass& Pass);

    /** Writes where the triangles of each of Batches are, for the shaders that find them by number */
    static void WriteSources(FVulkanScenePass& Pass, TArrayView<const MInstanceScene::FBatch> Batches);

    /** Works out the light of what each pixel shows, and how far it moved; nothing without a visibility buffer */
    static void Resolve(FVulkanScenePass& Pass, const struct FCullConstants& Cull);
};
