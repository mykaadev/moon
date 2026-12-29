#include "Rendering/Vulkan/Libraries/LVulkanVisibilityLibrary.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanAntiAliasingLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanClustersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanGraphsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanMeshPassLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

bool LVulkanVisibilityLibrary::IsUsed(const FVulkanScenePass& Pass)
{
    // These views show the drawing of the triangles itself
    const ESceneViewMode Mode = Pass.Scene->View.ViewMode;
    const bool bDrawing = Mode == ESceneViewMode::Wireframe || Mode == ESceneViewMode::Complexity
        || Mode == ESceneViewMode::Overdraw;
    return Pass.Scene->Settings.bVisibilityBuffer && !bDrawing;
}

void LVulkanVisibilityLibrary::Reserve(FVulkanScenePass& Pass)
{
    if (IsUsed(Pass) && !Pass.Images->Shown.IsValid())
    {
        Pass.Images->Shown =
            Pass.Device->MakeTarget(Pass.Size, MVulkanScenePipelines::ShownFormat, "Visibility buffer");
    }
    LVulkanGraphsLibrary::Reserve(Pass);
}

void LVulkanVisibilityLibrary::WriteSources(FVulkanScenePass& Pass, TArrayView<const MInstanceScene::FBatch> Batches)
{
    FVulkanViewSlot& InFlight = Pass.GetSlot();
    Pass.Device->ReserveBuffer(InFlight.MeshSources, static_cast<uint64>(Batches.Num()) * sizeof(FMeshSource),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Mesh sources");
    FMeshSource* const Sources = static_cast<FMeshSource*>(InFlight.MeshSources->Mapped);
    for (int32 Index = 0; Index < Batches.Num(); ++Index)
    {
        const MInstanceScene::FBatch& Batch = Batches[Index];
        if (Batch.Count == 0)
        {
            continue;
        }
        const FMeshPage& Page = Pass.Meshes->GetMeshPage(Batch.Run.Page);
        const VkDeviceSize First = static_cast<VkDeviceSize>(Batch.Run.VertexOffset);
        FMeshSource Source;
        Source.Indices = Pass.Meshes->GetMeshPage(Batch.Run.IndexPage).Indices->Address;
        Source.Positions = Page.Positions->Address + First * sizeof(FVector);
        Source.Attributes = Page.Attributes->Address + First * sizeof(FMeshAttributes);
        Source.LastPositions = Batch.Run.LastPositions;
        Source.FirstVertex = static_cast<uint32>(Batch.Run.VertexOffset);
        Source.FirstIndex = Batch.Run.FirstIndex;
        Source.TwoSided = (Batch.Run.State & MInstanceScene::StateTwoSided) != 0 ? 1u : 0u;
        Sources[Index] = Source;
    }
    Pass.Device->FlushBuffer(*InFlight.MeshSources);
}

void LVulkanVisibilityLibrary::Resolve(FVulkanScenePass& Pass, const FCullConstants& Cull)
{
    if (!IsUsed(Pass))
    {
        return;
    }
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Meshes.Resolve");
    const VkCommandBuffer Commands = Pass.Commands;
    const FVulkanSceneImages& Images = *Pass.Images;
    const FVulkanViewState& State = *Pass.State;
    const bool bDraws = !Pass.Batches.IsEmpty();
    FGpuAccess Accesses[16] = {
        FGpuAccess(*Images.Light, EGpuUse::ColorTarget),
        FGpuAccess(*Images.Shown, EGpuUse::ShaderRead),
        FGpuAccess(*State.Exposure, EGpuUse::ShaderRead),
    };
    int32 Count = 3;
    if (bDraws)
    {
        const FVulkanGpuScene& Gpu = *Pass.Gpu;
        Accesses[Count++] = FGpuAccess(*Pass.GetSlot().Visible, EGpuUse::ShaderRead);
        Accesses[Count++] = FGpuAccess(*Gpu.Primitives, EGpuUse::ShaderRead);
        Accesses[Count++] = FGpuAccess(*Gpu.Sections, EGpuUse::ShaderRead);
        Accesses[Count++] = FGpuAccess(*Gpu.LastPrimitives, EGpuUse::ShaderRead);
    }
    LVulkanShadowsLibrary::AddReadAccesses(Pass, Accesses, Count);
    LVulkanAntiAliasingLibrary::AddAccesses(Pass, Accesses, Count);
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Accesses, Count));
    const bool bLit = LVulkanMeshPassLibrary::GetPipeline(Pass.Scene->View.ViewMode) == EScenePipeline::Mesh;
    const bool bGraphs = bDraws && LVulkanGraphsLibrary::IsUsed(Pass);
    FMeshConstants Constants = bDraws ? LVulkanMeshPassLibrary::MakeConstants(Pass, Cull) : FMeshConstants();
    if (bGraphs)
    {
        LVulkanGraphsLibrary::Record(Pass, Constants, bLit);
    }
    LVulkanPipelinesLibrary::BeginRendering(Commands, VkRect2D(VkOffset2D(0, 0), Pass.Size), Images.Light->View, VK_NULL_HANDLE,
        VK_ATTACHMENT_LOAD_OP_CLEAR, VkClearColorValue(), State.bSmoothed ? Images.Velocity->View : VK_NULL_HANDLE);
    if (bDraws)
    {
        LVulkanPipelinesLibrary::SetFullViewport(Commands, Pass.Size);
        const EScenePipeline Plain = State.bSmoothed ? EScenePipeline::MovingResolve : EScenePipeline::Resolve;
        const EScenePipeline Graphs = State.bSmoothed ? EScenePipeline::MovingGraphResolve : EScenePipeline::GraphResolve;
        const EScenePipeline View = bGraphs ? EScenePipeline::DebugGraphResolve : EScenePipeline::DebugResolve;
        LVulkanSceneDrawsLibrary::Draw(Pass, bLit ? (bGraphs ? Graphs : Plain) : View, Constants);
    }
    vkCmdEndRendering(Commands);
}
