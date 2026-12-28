#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// Gives the shaders what each kind of thing gets in the views of a scene, so culling and shadows need not know any kind
class LVulkanDetailRulesLibrary final
{
public: // Functions
    LVulkanDetailRulesLibrary() = delete;

    /** Writes the rules of the camera and of the shadow map, and finds out whether those of the shadows changed */
    static void Plan(FVulkanScenePass& Pass);
};
