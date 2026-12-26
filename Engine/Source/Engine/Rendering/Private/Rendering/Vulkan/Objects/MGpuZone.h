#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"

#include <volk.h>

// Times the commands recorded while it lives, as a region named by a string literal
class MGpuZone final
{
public: // Functions
    /** Constructor */
    MGpuZone(MVulkanFrames& InFrames, VkCommandBuffer InCommands, const char* InName)
        : Frames(InFrames)
        , Commands(InCommands)
    {
        Frames.BeginZone(Commands, InName);
    }

    /** Ends the region */
    ~MGpuZone() { Frames.EndZone(Commands); }

    MGpuZone(const MGpuZone&) = delete;
    MGpuZone& operator=(const MGpuZone&) = delete;

private: // Variables
    /** The frame's recorder, which keeps its timestamps */
    MVulkanFrames& Frames;

    /** The commands it times */
    VkCommandBuffer Commands = VK_NULL_HANDLE;
};
