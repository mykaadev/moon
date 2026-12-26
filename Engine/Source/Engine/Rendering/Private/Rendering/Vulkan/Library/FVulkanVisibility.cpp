#include "Rendering/Vulkan/Library/FVulkanVisibility.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanAntiAliasing.h"
#include "Rendering/Vulkan/Library/FVulkanClusters.h"
#include "Rendering/Vulkan/Library/FVulkanMeshPass.h"
#include "Rendering/Vulkan/Library/FVulkanPipelines.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/Library/FVulkanShadows.h"
#include "Rendering/Vulkan/MGpuZone.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

bool FVulkanVisibility::IsUsed(const FVulkanScenePass& Pass)
{
    // These views show the drawing of the triangles itself
    const ESceneViewMode Mode = Pass.Scene->View.ViewMode;
    const bool bDrawing = Mode == ESceneViewMode::Wireframe || Mode == ESceneViewMode::Complexity
        || Mode == ESceneViewMode::Overdraw;
    return Pass.Scene->bVisibilityBuffer && !bDrawing;
}

void FVulkanVisibility::Reserve(FVulkanScenePass& Pass)
{
    if (IsUsed(Pass) && !Pass.Images->Shown.IsValid())
    {
        Pass.Images->Shown =
            Pass.Device->MakeTarget(Pass.Size, MVulkanScenePipelines::ShownFormat, "Visibility buffer");
    }
}

void FVulkanVisibility::WriteSources(FVulkanScenePass& Pass, TArrayView<const MInstanceScene::FBatch> Batches)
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

void FVulkanVisibility::Resolve(FVulkanScenePass& Pass, const FCullConstants& Cull)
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
    FVulkanShadows::AddReadAccesses(Pass, Accesses, Count);
    FVulkanAntiAliasing::AddAccesses(Pass, Accesses, Count);
    FVulkanBarriers::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Accesses, Count));
    FVulkanPipelines::BeginRendering(Commands, VkRect2D(VkOffset2D(0, 0), Pass.Size), Images.Light->View, VK_NULL_HANDLE,
        VK_ATTACHMENT_LOAD_OP_CLEAR, VkClearColorValue(), State.bSmoothed ? Images.Velocity->View : VK_NULL_HANDLE);
    if (bDraws)
    {
        FVulkanPipelines::SetFullViewport(Commands, Pass.Size);
        const bool bLit = FVulkanMeshPass::GetPipeline(Pass.Scene->View.ViewMode) == EScenePipeline::Mesh;
        const EScenePipeline Lit = State.bSmoothed ? EScenePipeline::MovingResolve : EScenePipeline::Resolve;
        FVulkanSceneDraws::Draw(Pass, bLit ? Lit : EScenePipeline::DebugResolve, FVulkanMeshPass::MakeConstants(Pass, Cull));
    }
    vkCmdEndRendering(Commands);
}
