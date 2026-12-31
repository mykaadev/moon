#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// The view's lights and their grid in buffers, for every shader that reads the scene's constants
class LVulkanLightGridLibrary final
{
public: // Functions
    LVulkanLightGridLibrary() = delete;

    /** Writes the view's lights and their grid for the frame in flight, and says in Constants where they are */
    static void WriteConstants(FVulkanScenePass& Pass, struct FLightGridConstants& Constants);
};
