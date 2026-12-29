#include "Rendering/Vulkan/Libraries/LVulkanPosingLibrary.h"

#include "Assets/Meshes/Types/FMeshPose.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <cstring>

void LVulkanPosingLibrary::Record(VkCommandBuffer Commands, MVulkanFrames& Frames, MVulkanDevice& Device,
    const MVulkanAssetStore& Meshes, const MVulkanScenePipelines& Pipelines, const MInstanceScene& Instances,
    FVulkanGpuScene& Gpu, uint64 Frame)
{
    const TArray<MInstanceScene::FPosedMesh> Posed = Instances.GetPosedMeshes();
    if (Posed.IsEmpty())
    {
        return;
    }
    ENGINE_TRACE_SCOPE("Render.Posing");
    ENGINE_TRACE_COUNTER("Render.PosedMeshes", Posed.Num());
    const MGpuZone Zone(Frames, Commands, "GPU.Posing");
    const TArray<int32> Firsts = WriteBones(Device, Posed, Gpu, Frame);

    // Each mesh writes only its own corners, so none waits for another
    UseCorners(Commands, Meshes, Frame, EGpuUse::ShaderWrite);
    Pipelines.Bind(Commands, EScenePipeline::Posing);
    [[maybe_unused]] int64 Corners = 0;
    const VkDeviceAddress Bones = Gpu.Bones[Frame % FramesInFlight]->Address;
    for (int32 Index = 0; Index < Posed.Num(); ++Index)
    {
        const MInstanceScene::FPosedMesh& Mesh = Posed[Index];
        const FMeshPage& From = Meshes.GetMeshPage(Mesh.Rest->Page);
        const FMeshPage& To = Meshes.GetMeshPage(Mesh.Range->Page);
        FPosingConstants Constants;
        Constants.Weights = Mesh.Rest->Weights;
        Constants.RestPositions = From.Positions->Address + Mesh.Rest->FirstVertex * sizeof(FVector);
        Constants.RestAttributes = From.Attributes->Address + Mesh.Rest->FirstVertex * sizeof(FMeshAttributes);
        const VkDeviceAddress Given = Bones + static_cast<VkDeviceSize>(Firsts[Index]) * sizeof(float);
        (Mesh.Pose->Corners.IsEmpty() ? Constants.Bones : Constants.Given) = Given;
        Constants.Positions = To.Positions->Address + Mesh.Range->FirstVertex * sizeof(FVector);
        Constants.Attributes = To.Attributes->Address + Mesh.Range->FirstVertex * sizeof(FMeshAttributes);
        Constants.LastPositions = Mesh.Range->LastPositions;
        Constants.CornerCount = static_cast<uint32>(Mesh.CornerCount);
        if (Mesh.BeforeCount > 0)
        {
            Constants.Before = Meshes.GetMeshPage(Mesh.Before->Page).Positions->Address + Mesh.Before->FirstVertex * sizeof(FVector);
            Constants.BeforeCount = static_cast<uint32>(Mesh.BeforeCount);
        }
        Corners += Mesh.CornerCount;
        Pipelines.PushConstants(Commands, Constants);
        vkCmdDispatch(Commands, (Constants.CornerCount + CornersPerGroup - 1) / CornersPerGroup, 1, 1);
    }
    ENGINE_TRACE_COUNTER("Render.PosedCorners", Corners);
    UseCorners(Commands, Meshes, Frame, EGpuUse::VertexRead);
}

TArray<int32> LVulkanPosingLibrary::WriteBones(
    MVulkanDevice& Device, TArrayView<const MInstanceScene::FPosedMesh> Posed, FVulkanGpuScene& Gpu, uint64 Frame)
{
    TArray<int32> First;
    First.Reserve(Posed.Num());
    int32 Count = 0;
    for (const MInstanceScene::FPosedMesh& Mesh : Posed)
    {
        First.Add(Count);
        // Rows of four numbers start at whole ones, so corners fill up to that
        Count += Mesh.Pose->Corners.IsEmpty() ? Mesh.Pose->Bones.Num() * NumbersPerBone : (Mesh.Pose->Corners.Num() * NumbersPerCorner + 3) / 4 * 4;
    }
    TUniquePtr<FVulkanBuffer>& Buffer = Gpu.Bones[Frame % FramesInFlight];
    Device.ReserveBuffer(Buffer, static_cast<uint64>(Count) * sizeof(float),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Bones");
    for (int32 Index = 0; Index < Posed.Num(); ++Index)
    {
        const MInstanceScene::FPosedMesh& Mesh = Posed[Index];
        float* Written = static_cast<float*>(Buffer->Mapped) + First[Index];
        if (const TArray<FPosedCorner>& Corners = Mesh.Pose->Corners; !Corners.IsEmpty())
        {
            std::memcpy(Written, Corners.GetData(), static_cast<std::size_t>(Corners.Num()) * sizeof(FPosedCorner));
            continue;
        }
        for (const FMatrix44& Bone : Mesh.Pose->Bones)
        {
            for (int32 Number = 0; Number < NumbersPerBone; ++Number)
            {
                *Written++ = Bone.M[Number % 4][Number / 4];
            }
        }
    }
    Device.FlushBuffer(*Buffer);
    return First;
}

void LVulkanPosingLibrary::UseCorners(VkCommandBuffer Commands, const MVulkanAssetStore& Meshes, uint64 Frame, EGpuUse Use)
{
    TArray<FGpuAccess> Accesses;
    for (const TUniquePtr<FMeshPage>& Page : Meshes.GetMeshPages())
    {
        if (!Page.IsValid())
        {
            continue;
        }
        Accesses.Add(FGpuAccess(*Page->Positions, Use));
        Accesses.Add(FGpuAccess(*Page->Attributes, Use));
        if (Page->LastPositions.IsValid())
        {
            Accesses.Add(FGpuAccess(*Page->LastPositions, Use));
        }
    }
    LVulkanBarriersLibrary::Use(Commands, Frame, Accesses);
}
