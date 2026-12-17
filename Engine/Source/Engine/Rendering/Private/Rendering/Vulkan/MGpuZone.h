#pragma once

#include "CoreMinimal.h"
#include "Rendering/Vulkan/MVulkanFrames.h"

#include <volk.h>

// Times the commands recorded while it lives, as a region that Insights and GPU debuggers show under
// its name, a string literal
//
//     const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Sky");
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
