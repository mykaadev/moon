#pragma once

#include "CoreMinimal.h"

#include <volk.h>

// How the GPU uses an image or a buffer in a pass
enum class EGpuUse : uint8
{
    None,          // Not used yet: what it holds does not matter
    ShaderRead,    // Sampled, depth images too, or read from a buffer, by shaders
    ShaderWrite,   // Written and read by compute shaders
    IndirectRead,  // Read as indirect draw commands
    VertexRead,    // Read as vertices and indices
    ColorTarget,   // Drawn into as a color attachment
    DepthTarget,   // Drawn into as a depth attachment, tested and written
    TransferRead,  // Copied or blitted from
    TransferWrite, // Copied or blitted into
    HostRead,      // Read back by the CPU once the frame is done
    Present,       // Shown in the window
};

// What one barrier between two uses of a resource holds
struct FBarrierPlan final
{
    /** True when a barrier is needed: a write is on either side, or an image's layout changes */
    bool bNeeded = false;

    /** True when a write is on either side, so the order matters even for a buffer, which has no layout */
    bool bHazard = false;

    /** The stages and the memory accesses of the use before, which the use after waits for */
    VkPipelineStageFlags2 SourceStages = VK_PIPELINE_STAGE_2_NONE;
    VkAccessFlags2 SourceAccess = VK_ACCESS_2_NONE;

    /** The stages and the memory accesses of the use after */
    VkPipelineStageFlags2 TargetStages = VK_PIPELINE_STAGE_2_NONE;
    VkAccessFlags2 TargetAccess = VK_ACCESS_2_NONE;

    /** An image's layout before and after */
    VkImageLayout OldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VkImageLayout NewLayout = VK_IMAGE_LAYOUT_UNDEFINED;
};

// One image or buffer that a pass uses, and how
//
//     FVulkanBarriers::Use(Commands, Frame, FGpuAccess(Light, EGpuUse::ShaderRead));
struct FGpuAccess final
{
    /** Constructor */
    FGpuAccess() = default;

    /** Constructor */
    FGpuAccess(struct FVulkanImage& InImage, EGpuUse InUse)
        : Image(&InImage)
        , Use(InUse)
    {
    }

    /** Constructor */
    FGpuAccess(struct FVulkanBuffer& InBuffer, EGpuUse InUse)
        : Buffer(&InBuffer)
        , Use(InUse)
    {
    }

    /** The image, or null for a buffer */
    struct FVulkanImage* Image = nullptr;

    /** The buffer, or null for an image */
    struct FVulkanBuffer* Buffer = nullptr;

    /** How the pass uses it */
    EGpuUse Use = EGpuUse::ShaderRead;
};

// The barriers between passes, found from how each pass uses its images and buffers. Each
// resource keeps its last use; a pass names what it uses next, and one call records the one
// barrier that orders them:
//
//     const FGpuAccess Accesses[] = {
//         FGpuAccess(Light, EGpuUse::ColorTarget), FGpuAccess(Draws, EGpuUse::IndirectRead)};
//     FVulkanBarriers::Use(Commands, Frame, Accesses);
class FVulkanBarriers final
{
public: // Functions
    FVulkanBarriers() = delete;

    /** The barrier between a use Before and a use After of one resource */
    [[nodiscard]] static FBarrierPlan Plan(EGpuUse Before, EGpuUse After);

    /** Records one barrier that readies each of Accesses for its use, in the frame Frame, and keeps that use as each
     *  one's last. A last use from an earlier frame is waited for as any earlier work */
    static void Use(VkCommandBuffer Commands, uint64 Frame, TArrayView<const FGpuAccess> Accesses);

    /** The same for one resource alone */
    static void Use(VkCommandBuffer Commands, uint64 Frame, const FGpuAccess& Access);

    /** Records one barrier for a color image that no resource tracks, as the window's, between its use Before and its
     *  use After. A use Before of None waits for all earlier work, as the wait for the window's image */
    static void UseUntracked(VkCommandBuffer Commands, VkImage Image, EGpuUse Before, EGpuUse After);

    /** Records the barriers Memory and Images in one call */
    static void Record(VkCommandBuffer Commands, TArrayView<const VkMemoryBarrier2> Memory,
        TArrayView<const VkImageMemoryBarrier2> Images);

private: // Types
    // What one use does to a resource
    struct FUseInfo final
    {
        /** Constructor */
        FUseInfo() = default;

        /** Constructor */
        FUseInfo(VkPipelineStageFlags2 InStages, VkAccessFlags2 InAccess, VkImageLayout InLayout, bool bInWrites)
            : Stages(InStages)
            , Access(InAccess)
            , Layout(InLayout)
            , bWrites(bInWrites)
        {
        }

        /** The stages that touch it */
        VkPipelineStageFlags2 Stages = VK_PIPELINE_STAGE_2_NONE;

        /** The memory accesses they make */
        VkAccessFlags2 Access = VK_ACCESS_2_NONE;

        /** The layout an image must be in */
        VkImageLayout Layout = VK_IMAGE_LAYOUT_UNDEFINED;

        /** True when the use writes */
        bool bWrites = false;
    };

private:
    /** What Use does to a resource */
    [[nodiscard]] static FUseInfo Describe(EGpuUse Use);

    /** The barrier Plan describes for the image Image; Aspect says whether it holds colors or depth */
    [[nodiscard]] static VkImageMemoryBarrier2 MakeImageBarrier(
        const FBarrierPlan& Plan, VkImage Image, VkImageAspectFlags Aspect);
};
