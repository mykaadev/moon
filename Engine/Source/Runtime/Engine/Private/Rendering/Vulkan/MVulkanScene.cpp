#include "Rendering/Vulkan/MVulkanScene.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Data/FMeshData.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"

#include "Shaders/Cull.spv.h"
#include "Shaders/Exposure.spv.h"
#include "Shaders/Mesh.spv.h"
#include "Shaders/Tonemap.spv.h"

#include <cstddef>
#include <cstring>

// Frames a target may go without a scene before its images are released
static constexpr uint64 UnusedFrames = 120;

// The scene's constants as the mesh shader reads them
struct FSceneConstants final
{
    /** World to clip space, by column */
    float ViewProjection[16];

    /** The eye, then the sun's direction, the sun's light and the sky's light, each padded to four floats */
    float Eye[4];
    float SunDirection[4];
    float SunLight[4];
    float AmbientLight[4];
};

// One placed mesh run as the shaders read it
struct FInstanceData final
{
    /** Mesh to world space, by column, relative to the eye */
    float World[16];

    /** The material */
    float BaseColor[4];
    float Emissive[4];

    /** The sphere around it: center and radius */
    float Sphere[4];
    float Metallic;
    float Roughness;
    uint32 Texture;

    /** Its draw */
    uint32 Batch;
};
static_assert(sizeof(FInstanceData) == 128, "The shaders read 128 bytes per instance");

// What the mesh shader gets
struct FMeshConstants final
{
    /** Where the scene's constants, the exposure, the instances and the visible lists are */
    VkDeviceAddress Scene;
    VkDeviceAddress Exposure;
    VkDeviceAddress Instances;
    VkDeviceAddress Visible;
};

// What the culling shader gets
struct FCullConstants final
{
    /** Where the instances, the draws and the visible lists are */
    VkDeviceAddress Instances;
    VkDeviceAddress Commands;
    VkDeviceAddress Visible;

    /** How many instances there are */
    uint32 Count;
    uint32 Unused;

    /** The view's planes, pointing in */
    float Planes[6][4];
};
static_assert(sizeof(FCullConstants) == 128, "The culling shader reads 128 bytes of constants");

// What the tonemap shader gets
struct FTonemapConstants final
{
    /** Where the exposure is */
    VkDeviceAddress Exposure;

    /** The scene light image's texture index */
    uint32 Texture;

    /** 0 for AgX, 1 for PBR Neutral */
    uint32 Tonemapper;
};

// What the exposure shader gets
struct FExposureConstants final
{
    /** Where the exposure is */
    VkDeviceAddress Exposure;

    /** The scene light image's texture index */
    uint32 Texture;

    /** Seconds since the last frame */
    float DeltaTime;

    /** The set exposure value and the compensation */
    float ManualEv100;
    float Compensation;

    /** 1 to measure */
    uint32 Automatic;

    /** The range automatic exposure stays in, and how fast it follows */
    float MinimumEv100;
    float MaximumEv100;
    float Speed;
};

// The exposure as the shaders keep it
struct FExposureState final
{
    float Ev100;
    float Exposure;
    float Scale;
    float Measured;
};

TResult<TUniquePtr<MVulkanScene>> MVulkanScene::Create(MVulkanDevice& InDevice)
{
    TUniquePtr<MVulkanScene> Scene(new MVulkanScene(InDevice));
    if (const TResult<void> Result = Scene->CreatePipelines(); Result.IsError())
    {
        return Result.GetError();
    }
    return Scene;
}

MVulkanScene::MVulkanScene(MVulkanDevice& InDevice)
    : Device(InDevice)
{
}

MVulkanScene::~MVulkanScene()
{
    const VkDevice Handle = Device.GetDevice();
    vkDeviceWaitIdle(Handle);
    for (auto& [Key, Targets] : Views)
    {
        Device.ReleaseLater(MoveTemp(Targets.Light));
        Device.ReleaseLater(MoveTemp(Targets.Depth));
        Device.ReleaseLater(MoveTemp(Targets.Exposure));
        for (int32 Slot = 0; Slot < 2; ++Slot)
        {
            Device.ReleaseLater(MoveTemp(Targets.Constants[Slot]));
            Device.ReleaseLater(MoveTemp(Targets.Instances[Slot]));
            Device.ReleaseLater(MoveTemp(Targets.DrawCommands[Slot]));
            Device.ReleaseLater(MoveTemp(Targets.Visible[Slot]));
        }
    }
    vkDestroyPipeline(Handle, CullPipeline, nullptr);
    vkDestroyPipelineLayout(Handle, CullLayout, nullptr);
    vkDestroyPipeline(Handle, MeshPipeline, nullptr);
    vkDestroyPipeline(Handle, TonemapPipeline, nullptr);
    vkDestroyPipeline(Handle, ExposurePipeline, nullptr);
    vkDestroyPipelineLayout(Handle, GraphicsLayout, nullptr);
    vkDestroyPipelineLayout(Handle, ComputeLayout, nullptr);
}

void MVulkanScene::Record(VkCommandBuffer Commands, const FDrawScene& Scene, const void* Key, uint64 Frame)
{
    const VkExtent2D Size{static_cast<uint32>(FMath::Max(Scene.ViewportSize.X, 1.0f)), static_cast<uint32>(FMath::Max(Scene.ViewportSize.Y, 1.0f))};
    FViewTargets& Targets = FindTargets(Key, Size);
    Targets.LastFrame = Frame;

    // The scene's constants, written where this frame's GPU work reads them
    const FSceneView& View = Scene.View;
    FSceneConstants Constants{};
    std::memcpy(Constants.ViewProjection, Scene.ViewProjection.M, sizeof(Constants.ViewProjection));
    const FVector Sun = View.SunDirection.GetSafeNormal();
    const float Eye[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    const float SunDirection[4] = {Sun.X, Sun.Y, Sun.Z, 0.0f};
    const float SunLight[4] = {View.SunLight.R, View.SunLight.G, View.SunLight.B, 0.0f};
    const float AmbientLight[4] = {View.SkyLight.R, View.SkyLight.G, View.SkyLight.B, 0.0f};
    std::memcpy(Constants.Eye, Eye, sizeof(Eye));
    std::memcpy(Constants.SunDirection, SunDirection, sizeof(SunDirection));
    std::memcpy(Constants.SunLight, SunLight, sizeof(SunLight));
    std::memcpy(Constants.AmbientLight, AmbientLight, sizeof(AmbientLight));
    FVulkanBuffer& ConstantBuffer = *Targets.Constants[Frame % 2];
    std::memcpy(ConstantBuffer.Mapped, &Constants, sizeof(Constants));
    vmaFlushAllocation(Device.GetAllocator(), ConstantBuffer.Allocation, 0, VK_WHOLE_SIZE);

    // The meshes, grouped into draws, then culled on the GPU: each draw shows only the instances in view
    const int32 Slot = static_cast<int32>(Frame % 2);
    const TArray<FBatch> Batches = WriteInstances(Scene, Targets, Slot);
    Device.BeginLabel(Commands, "Scene");
    MVulkanDevice::WaitForWrites(Commands);
    if (!Batches.IsEmpty())
    {
        FCullConstants Cull{};
        Cull.Instances = Targets.Instances[Slot]->Address;
        Cull.Commands = Targets.DrawCommands[Slot]->Address;
        Cull.Visible = Targets.Visible[Slot]->Address;
        Cull.Count = static_cast<uint32>(Scene.Meshes.Num());

        Scene.ViewProjection.GetViewPlanes(Cull.Planes);
        vkCmdBindPipeline(Commands, VK_PIPELINE_BIND_POINT_COMPUTE, CullPipeline);
        vkCmdPushConstants(Commands, CullLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Cull), &Cull);
        vkCmdDispatch(Commands, (Cull.Count + 63) / 64, 1, 1);
        MVulkanDevice::WaitForWrites(Commands);
    }
    MVulkanDevice::TransitionImage(Commands, *Targets.Light, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    MVulkanDevice::TransitionImage(Commands, *Targets.Depth, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
    const VkRenderingAttachmentInfo ColorAttachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Targets.Light->View,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.color = {.float32 = {0.0f, 0.0f, 0.0f, 0.0f}}},
    };
    const VkRenderingAttachmentInfo DepthAttachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Targets.Depth->View,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .clearValue = {.depthStencil = {0.0f, 0}},
    };
    const VkRenderingInfo Rendering{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, Size},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &ColorAttachment,
        .pDepthAttachment = &DepthAttachment,
    };
    vkCmdBeginRendering(Commands, &Rendering);
    const VkViewport Viewport{0.0f, 0.0f, static_cast<float>(Size.width), static_cast<float>(Size.height), 0.0f, 1.0f};
    const VkRect2D Scissor{{0, 0}, Size};
    vkCmdSetViewport(Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Commands, 0, 1, &Scissor);
    const VkDescriptorSet TextureSet = Device.GetTextureSet();
    vkCmdBindPipeline(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, MeshPipeline);
    vkCmdBindDescriptorSets(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, GraphicsLayout, 0, 1, &TextureSet, 0, nullptr);
    if (!Batches.IsEmpty())
    {
        const FMeshConstants Draw{
            .Scene = ConstantBuffer.Address,
            .Exposure = Targets.Exposure->Address,
            .Instances = Targets.Instances[Slot]->Address,
            .Visible = Targets.Visible[Slot]->Address,
        };
        vkCmdPushConstants(Commands, GraphicsLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Draw), &Draw);
    }
    for (int32 Index = 0; Index < Batches.Num(); ++Index)
    {
        const VkDeviceSize Offset = 0;
        vkCmdBindVertexBuffers(Commands, 0, 1, &Batches[Index].Vertices->Buffer, &Offset);
        vkCmdBindIndexBuffer(Commands, Batches[Index].Indices->Buffer, 0, VK_INDEX_TYPE_UINT32);
        vkCmdDrawIndexedIndirect(Commands, Targets.DrawCommands[Slot]->Buffer, static_cast<VkDeviceSize>(Index) * sizeof(VkDrawIndexedIndirectCommand), 1, sizeof(VkDrawIndexedIndirectCommand));
    }
    vkCmdEndRendering(Commands);
    MVulkanDevice::TransitionImage(Commands, *Targets.Light, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    // The exposure, from what was drawn
    const FExposureConstants Exposure{
        .Exposure = Targets.Exposure->Address,
        .Texture = Targets.Light->TextureIndex,
        .DeltaTime = Scene.DeltaTime,
        .ManualEv100 = View.ExposureValue,
        .Compensation = View.ExposureCompensation,
        .Automatic = View.bAutoExposure ? 1u : 0u,
        .MinimumEv100 = View.MinimumExposureValue,
        .MaximumEv100 = View.MaximumExposureValue,
        .Speed = View.AdaptationSpeed,
    };
    vkCmdBindPipeline(Commands, VK_PIPELINE_BIND_POINT_COMPUTE, ExposurePipeline);
    vkCmdBindDescriptorSets(Commands, VK_PIPELINE_BIND_POINT_COMPUTE, ComputeLayout, 0, 1, &TextureSet, 0, nullptr);
    vkCmdPushConstants(Commands, ComputeLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Exposure), &Exposure);
    vkCmdDispatch(Commands, 1, 1, 1);
    MVulkanDevice::WaitForWrites(Commands);
    Device.EndLabel(Commands);
}

void MVulkanScene::Composite(VkCommandBuffer Commands, const FDrawScene& Scene, const void* Key)
{
    const FViewTargets* const Targets = Views.Find(reinterpret_cast<uint64>(Key));
    if (Targets == nullptr)
    {
        return;
    }
    const VkViewport Viewport{Scene.ViewportPosition.X, Scene.ViewportPosition.Y, FMath::Max(Scene.ViewportSize.X, 1.0f), FMath::Max(Scene.ViewportSize.Y, 1.0f), 0.0f, 1.0f};
    const VkRect2D Scissor{{static_cast<int32>(FMath::Max(Scene.ViewportPosition.X, 0.0f)), static_cast<int32>(FMath::Max(Scene.ViewportPosition.Y, 0.0f))}, Targets->Light->Extent};
    vkCmdSetViewport(Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Commands, 0, 1, &Scissor);
    const VkDescriptorSet TextureSet = Device.GetTextureSet();
    const FTonemapConstants Constants{
        .Exposure = Targets->Exposure->Address,
        .Texture = Targets->Light->TextureIndex,
        .Tonemapper = Scene.View.Tonemapper == ETonemapper::AgX ? 0u : 1u,
    };
    vkCmdBindPipeline(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, TonemapPipeline);
    vkCmdBindDescriptorSets(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, GraphicsLayout, 0, 1, &TextureSet, 0, nullptr);
    vkCmdPushConstants(Commands, GraphicsLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Constants), &Constants);
    vkCmdDraw(Commands, 3, 1, 0, 0);
}

TArray<MVulkanScene::FBatch> MVulkanScene::WriteInstances(const FDrawScene& Scene, FViewTargets& Targets, int32 Slot)
{
    const int32 Count = Scene.Meshes.Num();
    TArray<FBatch> Batches;
    if (Count == 0)
    {
        return Batches;
    }

    // Instances of the same run of the same mesh side by side, so each run is one draw
    TArray<int32> Order;
    Order.Reserve(Count);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Order.Add(Index);
    }
    Order.Sort([&Scene](int32 Left, int32 Right)
    {
        const FDrawMesh& A = Scene.Meshes[Left];
        const FDrawMesh& B = Scene.Meshes[Right];
        if (A.Vertices != B.Vertices)
        {
            return reinterpret_cast<uintptr_t>(A.Vertices) < reinterpret_cast<uintptr_t>(B.Vertices);
        }
        return A.FirstIndex < B.FirstIndex;
    });

    Reserve(Targets.Instances[Slot], static_cast<uint64>(Count) * sizeof(FInstanceData), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Instances");
    Reserve(Targets.Visible[Slot], static_cast<uint64>(Count) * sizeof(uint32), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Visible instances");
    Reserve(Targets.DrawCommands[Slot], static_cast<uint64>(Count) * sizeof(VkDrawIndexedIndirectCommand), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT, true, "Draws");
    FInstanceData* const Instances = static_cast<FInstanceData*>(Targets.Instances[Slot]->Mapped);
    VkDrawIndexedIndirectCommand* const Draws = static_cast<VkDrawIndexedIndirectCommand*>(Targets.DrawCommands[Slot]->Mapped);
    for (int32 Position = 0; Position < Count; ++Position)
    {
        const FDrawMesh& Mesh = Scene.Meshes[Order[Position]];
        // Compared with its own copy: the draws' memory is for the GPU, and reading it back is slow
        const bool bNewBatch = Batches.IsEmpty() || Batches.Last().Vertices != Mesh.Vertices || Batches.Last().FirstIndex != Mesh.FirstIndex;
        if (bNewBatch)
        {
            Draws[Batches.Num()] = {.indexCount = Mesh.IndexCount, .instanceCount = 0, .firstIndex = Mesh.FirstIndex, .vertexOffset = 0, .firstInstance = static_cast<uint32>(Position)};
            Batches.Add({.Vertices = Mesh.Vertices, .Indices = Mesh.Indices, .FirstIndex = Mesh.FirstIndex});
        }

        // The sphere moves with the mesh and grows with its largest scale
        const FVector Center = Mesh.World.TransformPoint(Mesh.BoundsCenter);
        float LargestScale = 0.0f;
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            const float Length = FMath::Sqrt(Mesh.World.M[Axis][0] * Mesh.World.M[Axis][0] + Mesh.World.M[Axis][1] * Mesh.World.M[Axis][1] + Mesh.World.M[Axis][2] * Mesh.World.M[Axis][2]);
            LargestScale = FMath::Max(LargestScale, Length);
        }
        FInstanceData& Instance = Instances[Position];
        std::memcpy(Instance.World, Mesh.World.M, sizeof(Instance.World));
        const float BaseColor[4] = {Mesh.BaseColor.R, Mesh.BaseColor.G, Mesh.BaseColor.B, Mesh.BaseColor.A};
        const float Emissive[4] = {Mesh.Emissive.R, Mesh.Emissive.G, Mesh.Emissive.B, 0.0f};
        const float Sphere[4] = {Center.X, Center.Y, Center.Z, Mesh.BoundsRadius * LargestScale};
        std::memcpy(Instance.BaseColor, BaseColor, sizeof(BaseColor));
        std::memcpy(Instance.Emissive, Emissive, sizeof(Emissive));
        std::memcpy(Instance.Sphere, Sphere, sizeof(Sphere));
        Instance.Metallic = Mesh.Metallic;
        Instance.Roughness = Mesh.Roughness;
        Instance.Texture = Mesh.Texture;
        Instance.Batch = static_cast<uint32>(Batches.Num() - 1);
    }
    vmaFlushAllocation(Device.GetAllocator(), Targets.Instances[Slot]->Allocation, 0, VK_WHOLE_SIZE);
    vmaFlushAllocation(Device.GetAllocator(), Targets.DrawCommands[Slot]->Allocation, 0, VK_WHOLE_SIZE);
    return Batches;
}

void MVulkanScene::Reserve(TUniquePtr<FVulkanBuffer>& Buffer, uint64 Bytes, VkBufferUsageFlags Usage, bool bMapped, FStringView Label)
{
    if (Buffer.IsValid() && Buffer->Size >= Bytes)
    {
        return;
    }
    Device.ReleaseLater(MoveTemp(Buffer));

    // Room to grow, so a busier frame rarely makes a new buffer
    TResult<TUniquePtr<FVulkanBuffer>> Created = Device.CreateBuffer(FMath::Max<uint64>(Bytes + Bytes / 2, 4096), Usage, bMapped, Label);
    ENGINE_CHECKF(Created.IsOk(), "{}", Created.GetError().Message);
    Buffer = Created.StealValue();
}

void MVulkanScene::ReleaseUnused(uint64 Frame)
{
    for (const uint64 Key : Views.GetKeys())
    {
        FViewTargets& Targets = Views.FindChecked(Key);
        if (Targets.LastFrame + UnusedFrames < Frame)
        {
            Device.ReleaseLater(MoveTemp(Targets.Light));
            Device.ReleaseLater(MoveTemp(Targets.Depth));
            Device.ReleaseLater(MoveTemp(Targets.Exposure));
            for (int32 Slot = 0; Slot < 2; ++Slot)
            {
                Device.ReleaseLater(MoveTemp(Targets.Constants[Slot]));
                Device.ReleaseLater(MoveTemp(Targets.Instances[Slot]));
                Device.ReleaseLater(MoveTemp(Targets.DrawCommands[Slot]));
                Device.ReleaseLater(MoveTemp(Targets.Visible[Slot]));
            }
            Views.Remove(Key);
        }
    }
}

bool MVulkanScene::ReloadShader(FStringView Name, TArrayView<const uint32> Spirv, TResult<void>& OutResult)
{
    VkPipeline* Target = nullptr;
    TResult<VkPipeline> Created = MakeError("");
    if (Name == "Mesh")
    {
        Target = &MeshPipeline;
        Created = CreateMeshPipeline(Spirv);
    }
    else if (Name == "Tonemap")
    {
        Target = &TonemapPipeline;
        Created = CreateTonemapPipeline(Spirv);
    }
    else if (Name == "Cull")
    {
        Target = &CullPipeline;
        Created = CreateCullPipeline(Spirv);
    }
    else if (Name == "Exposure")
    {
        Target = &ExposurePipeline;
        Created = CreateExposurePipeline(Spirv);
    }
    else
    {
        return false;
    }
    if (Created.IsError())
    {
        OutResult = Created.GetError();
        return true;
    }
    vkDeviceWaitIdle(Device.GetDevice());
    vkDestroyPipeline(Device.GetDevice(), *Target, nullptr);
    *Target = Created.GetValue();
    OutResult = {};
    return true;
}

TResult<void> MVulkanScene::CreatePipelines()
{
    const VkDevice Handle = Device.GetDevice();
    const VkDescriptorSetLayout TextureLayout = Device.GetTextureLayout();
    const VkPushConstantRange GraphicsConstants{.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, .offset = 0, .size = sizeof(FMeshConstants)};
    const VkPipelineLayoutCreateInfo GraphicsInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &TextureLayout, .pushConstantRangeCount = 1, .pPushConstantRanges = &GraphicsConstants};
    const VkPushConstantRange ComputeConstants{.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, .offset = 0, .size = sizeof(FExposureConstants)};
    const VkPipelineLayoutCreateInfo ComputeInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &TextureLayout, .pushConstantRangeCount = 1, .pPushConstantRanges = &ComputeConstants};
    const VkPushConstantRange CullConstants{.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, .offset = 0, .size = sizeof(FCullConstants)};
    const VkPipelineLayoutCreateInfo CullInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .pushConstantRangeCount = 1, .pPushConstantRanges = &CullConstants};
    if (vkCreatePipelineLayout(Handle, &GraphicsInfo, nullptr, &GraphicsLayout) != VK_SUCCESS || vkCreatePipelineLayout(Handle, &ComputeInfo, nullptr, &ComputeLayout) != VK_SUCCESS || vkCreatePipelineLayout(Handle, &CullInfo, nullptr, &CullLayout) != VK_SUCCESS)
    {
        return MakeError("Cannot create the 3D pipelines' layouts.");
    }
    TResult<VkPipeline> Mesh = CreateMeshPipeline(MeshSpirv);
    TResult<VkPipeline> Tonemap = CreateTonemapPipeline(TonemapSpirv);
    TResult<VkPipeline> Exposure = CreateExposurePipeline(ExposureSpirv);
    TResult<VkPipeline> Cull = CreateCullPipeline(CullSpirv);
    CullPipeline = Cull.IsOk() ? Cull.GetValue() : VK_NULL_HANDLE;
    MeshPipeline = Mesh.IsOk() ? Mesh.GetValue() : VK_NULL_HANDLE;
    TonemapPipeline = Tonemap.IsOk() ? Tonemap.GetValue() : VK_NULL_HANDLE;
    ExposurePipeline = Exposure.IsOk() ? Exposure.GetValue() : VK_NULL_HANDLE;
    for (const TResult<VkPipeline>* Result : {&Mesh, &Tonemap, &Exposure, &Cull})
    {
        if (Result->IsError())
        {
            return Result->GetError();
        }
    }
    return {};
}

VkShaderModule MVulkanScene::CreateModule(TArrayView<const uint32> Spirv) const
{
    const VkShaderModuleCreateInfo Info{.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = static_cast<size_t>(Spirv.Num()) * sizeof(uint32), .pCode = Spirv.GetData()};
    VkShaderModule Module = VK_NULL_HANDLE;
    if (vkCreateShaderModule(Device.GetDevice(), &Info, nullptr, &Module) != VK_SUCCESS)
    {
        return VK_NULL_HANDLE;
    }
    return Module;
}

TResult<VkPipeline> MVulkanScene::CreateMeshPipeline(TArrayView<const uint32> Spirv)
{
    const VkShaderModule Module = CreateModule(Spirv);
    if (Module == VK_NULL_HANDLE)
    {
        return MakeError("Cannot load the mesh shader.");
    }
    const VkPipelineShaderStageCreateInfo Stages[] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = Module, .pName = "VertexMain"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = Module, .pName = "FragmentMain"},
    };
    const VkVertexInputBindingDescription Binding{.binding = 0, .stride = sizeof(FMeshVertex), .inputRate = VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription Attributes[] = {
        {.location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(FMeshVertex, Position)},
        {.location = 1, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(FMeshVertex, Normal)},
        {.location = 2, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(FMeshVertex, TextureCoordinate)},
    };
    const VkPipelineVertexInputStateCreateInfo VertexInput{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = 1,
        .pVertexBindingDescriptions = &Binding,
        .vertexAttributeDescriptionCount = 3,
        .pVertexAttributeDescriptions = Attributes,
    };
    const VkPipelineInputAssemblyStateCreateInfo Assembly{.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    const VkPipelineViewportStateCreateInfo ViewportState{.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1};

    // Both sides drawn: the shader turns the normal of a back face toward the eye
    const VkPipelineRasterizationStateCreateInfo Rasterization{.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE, .frontFace = VK_FRONT_FACE_CLOCKWISE, .lineWidth = 1.0f};
    const VkPipelineMultisampleStateCreateInfo Multisample{.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};

    // Nearer is larger: depth is reversed
    const VkPipelineDepthStencilStateCreateInfo DepthState{.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO, .depthTestEnable = VK_TRUE, .depthWriteEnable = VK_TRUE, .depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL};
    const VkPipelineColorBlendAttachmentState Blend{.blendEnable = VK_FALSE, .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT};
    const VkPipelineColorBlendStateCreateInfo BlendState{.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &Blend};
    const VkDynamicState DynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    const VkPipelineDynamicStateCreateInfo Dynamic{.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2, .pDynamicStates = DynamicStates};
    const VkFormat ColorFormat = LightFormat;
    const VkPipelineRenderingCreateInfo RenderingInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, .colorAttachmentCount = 1, .pColorAttachmentFormats = &ColorFormat, .depthAttachmentFormat = DepthFormat};
    const VkGraphicsPipelineCreateInfo PipelineInfo{
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &RenderingInfo,
        .stageCount = 2,
        .pStages = Stages,
        .pVertexInputState = &VertexInput,
        .pInputAssemblyState = &Assembly,
        .pViewportState = &ViewportState,
        .pRasterizationState = &Rasterization,
        .pMultisampleState = &Multisample,
        .pDepthStencilState = &DepthState,
        .pColorBlendState = &BlendState,
        .pDynamicState = &Dynamic,
        .layout = GraphicsLayout,
    };
    VkPipeline Pipeline = VK_NULL_HANDLE;
    const VkResult Result = vkCreateGraphicsPipelines(Device.GetDevice(), VK_NULL_HANDLE, 1, &PipelineInfo, nullptr, &Pipeline);
    vkDestroyShaderModule(Device.GetDevice(), Module, nullptr);
    if (Result != VK_SUCCESS)
    {
        return MakeError("Cannot create the mesh pipeline: Vulkan error {}.", static_cast<int32>(Result));
    }
    Device.SetName(VK_OBJECT_TYPE_PIPELINE, reinterpret_cast<uint64>(Pipeline), "Meshes");
    return Pipeline;
}

TResult<VkPipeline> MVulkanScene::CreateTonemapPipeline(TArrayView<const uint32> Spirv)
{
    const VkShaderModule Module = CreateModule(Spirv);
    if (Module == VK_NULL_HANDLE)
    {
        return MakeError("Cannot load the tonemap shader.");
    }
    const VkPipelineShaderStageCreateInfo Stages[] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = Module, .pName = "VertexMain"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = Module, .pName = "FragmentMain"},
    };
    const VkPipelineVertexInputStateCreateInfo VertexInput{.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    const VkPipelineInputAssemblyStateCreateInfo Assembly{.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    const VkPipelineViewportStateCreateInfo ViewportState{.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1};
    const VkPipelineRasterizationStateCreateInfo Rasterization{.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE, .lineWidth = 1.0f};
    const VkPipelineMultisampleStateCreateInfo Multisample{.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};

    // Over what the target holds, where the scene has something
    const VkPipelineColorBlendAttachmentState Blend{
        .blendEnable = VK_TRUE,
        .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorBlendOp = VK_BLEND_OP_ADD,
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .alphaBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };
    const VkPipelineColorBlendStateCreateInfo BlendState{.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &Blend};
    const VkDynamicState DynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    const VkPipelineDynamicStateCreateInfo Dynamic{.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2, .pDynamicStates = DynamicStates};
    const VkFormat ColorFormat = MVulkanFrames::ColorFormat;
    const VkPipelineRenderingCreateInfo RenderingInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, .colorAttachmentCount = 1, .pColorAttachmentFormats = &ColorFormat};
    const VkGraphicsPipelineCreateInfo PipelineInfo{
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &RenderingInfo,
        .stageCount = 2,
        .pStages = Stages,
        .pVertexInputState = &VertexInput,
        .pInputAssemblyState = &Assembly,
        .pViewportState = &ViewportState,
        .pRasterizationState = &Rasterization,
        .pMultisampleState = &Multisample,
        .pColorBlendState = &BlendState,
        .pDynamicState = &Dynamic,
        .layout = GraphicsLayout,
    };
    VkPipeline Pipeline = VK_NULL_HANDLE;
    const VkResult Result = vkCreateGraphicsPipelines(Device.GetDevice(), VK_NULL_HANDLE, 1, &PipelineInfo, nullptr, &Pipeline);
    vkDestroyShaderModule(Device.GetDevice(), Module, nullptr);
    if (Result != VK_SUCCESS)
    {
        return MakeError("Cannot create the tonemap pipeline: Vulkan error {}.", static_cast<int32>(Result));
    }
    Device.SetName(VK_OBJECT_TYPE_PIPELINE, reinterpret_cast<uint64>(Pipeline), "Tonemap");
    return Pipeline;
}

TResult<VkPipeline> MVulkanScene::CreateExposurePipeline(TArrayView<const uint32> Spirv)
{
    const VkShaderModule Module = CreateModule(Spirv);
    if (Module == VK_NULL_HANDLE)
    {
        return MakeError("Cannot load the exposure shader.");
    }
    const VkComputePipelineCreateInfo PipelineInfo{
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = Module, .pName = "MeasureMain"},
        .layout = ComputeLayout,
    };
    VkPipeline Pipeline = VK_NULL_HANDLE;
    const VkResult Result = vkCreateComputePipelines(Device.GetDevice(), VK_NULL_HANDLE, 1, &PipelineInfo, nullptr, &Pipeline);
    vkDestroyShaderModule(Device.GetDevice(), Module, nullptr);
    if (Result != VK_SUCCESS)
    {
        return MakeError("Cannot create the exposure pipeline: Vulkan error {}.", static_cast<int32>(Result));
    }
    Device.SetName(VK_OBJECT_TYPE_PIPELINE, reinterpret_cast<uint64>(Pipeline), "Exposure");
    return Pipeline;
}

TResult<VkPipeline> MVulkanScene::CreateCullPipeline(TArrayView<const uint32> Spirv)
{
    const VkShaderModule Module = CreateModule(Spirv);
    if (Module == VK_NULL_HANDLE)
    {
        return MakeError("Cannot load the culling shader.");
    }
    const VkComputePipelineCreateInfo PipelineInfo{
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = Module, .pName = "CullMain"},
        .layout = CullLayout,
    };
    VkPipeline Pipeline = VK_NULL_HANDLE;
    const VkResult Result = vkCreateComputePipelines(Device.GetDevice(), VK_NULL_HANDLE, 1, &PipelineInfo, nullptr, &Pipeline);
    vkDestroyShaderModule(Device.GetDevice(), Module, nullptr);
    if (Result != VK_SUCCESS)
    {
        return MakeError("Cannot create the culling pipeline: Vulkan error {}.", static_cast<int32>(Result));
    }
    Device.SetName(VK_OBJECT_TYPE_PIPELINE, reinterpret_cast<uint64>(Pipeline), "Culling");
    return Pipeline;
}

MVulkanScene::FViewTargets& MVulkanScene::FindTargets(const void* Key, VkExtent2D Size)
{
    FViewTargets& Targets = Views.FindOrAdd(reinterpret_cast<uint64>(Key));
    if (!Targets.Exposure.IsValid())
    {
        // The first exposure, until the first measure: a sunny day's
        TResult<TUniquePtr<FVulkanBuffer>> Exposure = Device.CreateBuffer(sizeof(FExposureState), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Exposure");
        ENGINE_CHECKF(Exposure.IsOk(), "{}", Exposure.GetError().Message);
        Targets.Exposure = Exposure.StealValue();
        const FExposureState Initial{.Ev100 = 15.0f, .Exposure = 1.0f / (1.2f * 32768.0f), .Scale = 1.0f, .Measured = 0.0f};
        const TResult<void> Uploaded = Device.Upload(*Targets.Exposure, TArrayView<const uint8>(reinterpret_cast<const uint8*>(&Initial), sizeof(Initial)));
        ENGINE_CHECKF(Uploaded.IsOk(), "{}", Uploaded.GetError().Message);
        for (TUniquePtr<FVulkanBuffer>& Constants : Targets.Constants)
        {
            TResult<TUniquePtr<FVulkanBuffer>> Created = Device.CreateBuffer(sizeof(FSceneConstants), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Scene constants");
            ENGINE_CHECKF(Created.IsOk(), "{}", Created.GetError().Message);
            Constants = Created.StealValue();
        }
    }
    if (!Targets.Light.IsValid() || Targets.Light->Extent.width != Size.width || Targets.Light->Extent.height != Size.height)
    {
        Device.ReleaseLater(MoveTemp(Targets.Light));
        Device.ReleaseLater(MoveTemp(Targets.Depth));
        TResult<TUniquePtr<FVulkanImage>> Light = Device.CreateImage(Size.width, Size.height, LightFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "Scene light");
        TResult<TUniquePtr<FVulkanImage>> Depth = Device.CreateImage(Size.width, Size.height, DepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, "Scene depth");
        ENGINE_CHECKF(Light.IsOk() && Depth.IsOk(), "Cannot create the images of a 3D scene.");
        Targets.Light = Light.StealValue();
        Targets.Depth = Depth.StealValue();
        Device.AddTexture(*Targets.Light);
    }
    return Targets;
}
