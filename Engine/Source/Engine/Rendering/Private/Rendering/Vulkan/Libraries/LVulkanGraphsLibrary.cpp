#include "Rendering/Vulkan/Libraries/LVulkanGraphsLibrary.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanVisibilityLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

bool LVulkanGraphsLibrary::IsUsed(const FVulkanScenePass& Pass)
{
    return LVulkanVisibilityLibrary::IsUsed(Pass) && !Pass.Meshes->GetSolidGraphs().IsEmpty();
}

void LVulkanGraphsLibrary::Reserve(FVulkanScenePass& Pass)
{
    if (!IsUsed(Pass))
    {
        return;
    }

    // Each pixel has a place in the list, and three numbers of light and movement
    const uint64 Pixels = static_cast<uint64>(Pass.Size.width) * Pass.Size.height;
    Pass.Device->ReserveBuffer(Pass.Images->GraphPixels, sizeof(FGraphPixels) + Pixels * 4 * sizeof(uint32),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, "Pixels of material graphs");
    Pass.Device->ReserveBuffer(Pass.Images->GraphDispatches, FGraphPixels::MaxGraphs * 4 * sizeof(uint32),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT, false, "Work of material graphs");
}

void LVulkanGraphsLibrary::Record(FVulkanScenePass& Pass, FMeshConstants& Constants, bool bLit)
{
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanBuffer& Pixels = *Pass.Images->GraphPixels;
    FVulkanBuffer& Dispatches = *Pass.Images->GraphDispatches;
    Constants.Graphs = Pixels.Address;
    {
        const MGpuZone Zone(*Pass.Frames, Commands, "GPU.Meshes.SortGraphs");
        FGraphPixels Empty;
        Empty.Dispatches = Dispatches.Address;
        LVulkanBarriersLibrary::Use(Commands, Pass.Frame, FGpuAccess(Pixels, EGpuUse::TransferWrite));
        vkCmdUpdateBuffer(Commands, Pixels.Buffer, 0, sizeof(Empty), &Empty);
        LVulkanBarriersLibrary::Use(Commands, Pass.Frame, FGpuAccess(Dispatches, EGpuUse::ShaderWrite));
        const VkExtent2D Groups = VkExtent2D((Pass.Size.width + 7) / 8, (Pass.Size.height + 7) / 8);
        RunStep(Pass, Constants, EScenePipeline::GraphCount, Groups);
        RunStep(Pass, Constants, EScenePipeline::GraphOffset, VkExtent2D(1, 1));
        RunStep(Pass, Constants, EScenePipeline::GraphPlace, Groups);
    }
    const MGpuZone Zone(*Pass.Frames, Commands, "GPU.Meshes.Graphs");
    const FGpuAccess Shading[] = {FGpuAccess(Pixels, EGpuUse::ShaderWrite), FGpuAccess(Dispatches, EGpuUse::IndirectRead)};
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, Shading);

    // No two shaders write the same pixel, so none waits for another
    const EGraphPipeline Lit = Pass.Wind != 0 ? EGraphPipeline::LitInWind : EGraphPipeline::Lit;
    for (const uint32 Graph : Pass.Meshes->GetSolidGraphs())
    {
        Constants.Graph = Graph;
        Pass.Pipelines->BindGraph(Commands, Pass.Meshes->GetGraph(Graph), bLit ? Lit : EGraphPipeline::View);
        Pass.Pipelines->PushConstants(Commands, Constants);
        vkCmdDispatchIndirect(Commands, Dispatches.Buffer, static_cast<VkDeviceSize>(Graph) * 4 * sizeof(uint32));
    }
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, FGpuAccess(Pixels, EGpuUse::ShaderRead));
}

void LVulkanGraphsLibrary::RunStep(FVulkanScenePass& Pass, const FMeshConstants& Constants, EScenePipeline Pipeline, VkExtent2D Size)
{
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(*Pass.Images->GraphPixels, EGpuUse::ShaderWrite));
    Pass.Bind(Pipeline);
    Pass.Pipelines->PushConstants(Pass.Commands, Constants);
    vkCmdDispatch(Pass.Commands, Size.width, Size.height, 1);
}
