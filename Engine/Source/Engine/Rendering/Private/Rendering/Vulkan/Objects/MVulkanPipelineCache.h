#pragma once

#include "Core/CoreMinimal.h"

#include <volk.h>

// The pipelines that the driver built before, in a file of the user, so that the next start of the program does not build them
// again. The driver keeps some itself, but all programs of the computer share that room, and it forgets when it is full
class MVulkanPipelineCache final
{
public: // Functions
    /** Starts with what an earlier run of this program left */
    explicit MVulkanPipelineCache(VkDevice InDevice);

    /** Keeps what this run added */
    ~MVulkanPipelineCache();

    MVulkanPipelineCache(const MVulkanPipelineCache&) = delete;
    MVulkanPipelineCache& operator=(const MVulkanPipelineCache&) = delete;

    /** What pipelines are created with; null when Vulkan could not make it, which only costs time */
    [[nodiscard]] VkPipelineCache Get() const { return Cache; }

private: // Functions
    /** The file for this program; empty when the user has no folder */
    [[nodiscard]] static FString FindPath();

    /** What the file at Path holds; nothing when there is none, it is damaged or it became too large */
    [[nodiscard]] static TArray<uint8> Load(FStringView Path);

    /** Writes the pipelines to Path when there are more than at the start */
    void Save() const;

private: // Variables
    /** The device */
    VkDevice Device = VK_NULL_HANDLE;

    /** The pipelines */
    VkPipelineCache Cache = VK_NULL_HANDLE;

    /** Where they are kept */
    FString Path;

    /** How many bytes they took at the start */
    size_t LoadedBytes = 0;
};
