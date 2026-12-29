#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"

#include <volk.h>

// Pipelines that threads of their own make together. A driver that has not kept a pipeline yet can take seconds for it, so the thread that
// draws may go on and ask each frame whether they are done
class MVulkanPipelineBatch final
{
public: // Functions
    /** Starts to make a pipeline of each of InDescs with InLayout. What they point at must live until this is gone. WorkerCount threads work on
     * them; with 0 they are made here */
    MVulkanPipelineBatch(const class MVulkanDevice& InDevice, VkPipelineLayout InLayout, TArray<FPipelineDesc> InDescs, int32 WorkerCount);

    /** Waits for the pipelines and destroys those that nobody took */
    ~MVulkanPipelineBatch();

    MVulkanPipelineBatch(const MVulkanPipelineBatch&) = delete;
    MVulkanPipelineBatch& operator=(const MVulkanPipelineBatch&) = delete;

    /** Whether all are made, or failed */
    [[nodiscard]] bool IsDone() const;

    /** The pipelines, in the order of their descriptions, after waiting for them: all of them, or none and an error. They belong to the caller */
    [[nodiscard]] TResult<TArray<VkPipeline>> Take();

private: // Variables
    /** The device, and the layout that the pipelines share */
    const class MVulkanDevice& Device;
    VkPipelineLayout Layout = VK_NULL_HANDLE;

    /** How each is made, and the pipeline or why there is none */
    TArray<FPipelineDesc> Descs;
    TArray<TResult<VkPipeline>> Made;

    /** The threads, which end before what they write to */
    MJobSystem Threads;
    FJobHandle Job;
};
