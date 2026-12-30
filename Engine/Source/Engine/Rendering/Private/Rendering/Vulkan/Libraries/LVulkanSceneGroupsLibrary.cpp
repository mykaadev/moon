#include "Rendering/Vulkan/Libraries/LVulkanSceneGroupsLibrary.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"

#include <cstring>

// What starts the tests of members: one dispatch for the camera, and one for all levels of shadow pages
struct FGroupDispatches final
{
    FClusterDispatch Camera;
    FClusterDispatch Shadows;
};

VkDeviceAddress LVulkanSceneGroupsLibrary::Prepare(FVulkanScenePass& Pass)
{
    MVulkanDevice& Device = *Pass.Device;
    FVulkanViewState& State = *Pass.State;
    TUniquePtr<FVulkanBuffer>& Buffer = Pass.GetSlot().GroupWork;
    static constexpr VkBufferUsageFlags Storage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;

    // The camera and the shadow pages may each show every group
    const uint64 ListBytes = static_cast<uint64>(LMathLibrary::Max(Pass.GroupCount, 1)) * sizeof(FGroupTask);
    Device.ReserveBuffer(State.GroupTasks, 2 * ListBytes, Storage, false, "Scene groups to test");
    Device.ReserveBuffer(State.GroupDispatch, sizeof(FGroupDispatches), Storage | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT, false,
        "Scene group dispatches");
    Device.ReserveBuffer(Buffer, sizeof(FGroupWork), Storage, true, "Scene group work");

    FGroupWork Work;
    Work.Groups = Pass.Gpu->Groups->Address;
    Work.Camera.Tasks = State.GroupTasks->Address;
    Work.Camera.Dispatch = State.GroupDispatch->Address + offsetof(FGroupDispatches, Camera);
    Work.Shadows.Tasks = State.GroupTasks->Address + ListBytes;
    Work.Shadows.Dispatch = State.GroupDispatch->Address + offsetof(FGroupDispatches, Shadows);
    Work.Count = static_cast<uint32>(Pass.GroupCount);
    Work.ShowCulled = Pass.Scene->View.Look.bCulledClusters ? 1u : 0u;
    std::memcpy(Buffer->Mapped, &Work, sizeof(Work));
    Device.FlushBuffer(*Buffer);
    return Buffer->Address;
}

void LVulkanSceneGroupsLibrary::WriteConstants(FVulkanScenePass& Pass, FSceneConstants& Constants)
{
    if (Pass.Scene->View.Look.Color != EViewColor::SceneGroups)
    {
        return;
    }
    MInstanceScene& Instances = *Pass.Scene->Instances;
    TUniquePtr<FVulkanBuffer>& Buffer = Pass.GetSlot().SectionGroups;
    Pass.Device->ReserveBuffer(Buffer, static_cast<uint64>(Instances.GetSections().Num()) * sizeof(uint32), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true,
        "Groups of sections");
    uint32* const Numbers = static_cast<uint32*>(Buffer->Mapped);
    const TArrayView<const MSceneGroups::FGroup> Groups = Instances.GetGroups().GetGroups();
    for (int32 Index = 0; Index < Groups.Num(); ++Index)
    {
        for (uint32 Member = 0; Member < Groups[Index].Count; ++Member)
        {
            Numbers[Groups[Index].Members[Member]] = static_cast<uint32>(Index);
        }
    }
    Pass.Device->FlushBuffer(*Buffer);
    Constants.SectionGroups = Buffer->Address;
}

void LVulkanSceneGroupsLibrary::Record(FVulkanScenePass& Pass, const FCullConstants& Cull)
{
    const VkCommandBuffer Commands = Pass.Commands;
    const FVulkanViewState& State = *Pass.State;
    const MGpuZone Zone(*Pass.Frames, Commands, "GPU.Culling.Groups");
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, FGpuAccess(*State.GroupDispatch, EGpuUse::TransferWrite));
    const FGroupDispatches Empty;
    vkCmdUpdateBuffer(Commands, State.GroupDispatch->Buffer, 0, sizeof(Empty), &Empty);

    const bool bShadows = Cull.Pass != 2 && Pass.ShadowLevels > 0;
    FGpuAccess Accesses[7] = {
        FGpuAccess(*State.GroupDispatch, EGpuUse::ShaderWrite),
        FGpuAccess(*State.GroupTasks, EGpuUse::ShaderWrite),
        FGpuAccess(*Pass.Gpu->Groups, EGpuUse::ShaderRead),
    };
    int32 Count = 3;
    if (State.VisibleCounter.IsValid())
    {
        Accesses[Count++] = FGpuAccess(*State.VisibleCounter, EGpuUse::ShaderWrite);
    }
    if (bShadows)
    {
        Accesses[Count++] = FGpuAccess(*State.ShadowMemory, EGpuUse::ShaderRead);
        Accesses[Count++] = FGpuAccess(*State.ShadowArgs, EGpuUse::IndirectRead);
    }
    if (Cull.Pass == 2)
    {
        Accesses[Count++] = FGpuAccess(*State.Pyramid, EGpuUse::ShaderRead);
    }
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Accesses, Count));

    FGroupCullConstants Constants;
    Constants.Work = Cull.Groups;
    Constants.Views = Cull.Views;
    Constants.Occlusion = Cull.Occlusion;
    Constants.Shadows = Cull.Shadows;
    Constants.Counts = Cull.Counts;
    Constants.Eye = Cull.Eye;
    Constants.Pass = Cull.Pass;
    LVulkanSceneDrawsLibrary::Dispatch(Pass, EScenePipeline::GroupCull, Constants, VkExtent2D((static_cast<uint32>(Pass.GroupCount) + 63) / 64, 1));
    if (bShadows)
    {
        LVulkanShadowsLibrary::CullGroups(Pass, Constants);
    }

    // The shaders read the dispatches too, which the barrier of the tasks covers
    const FGpuAccess Found[] = {
        FGpuAccess(*State.GroupTasks, EGpuUse::ShaderRead), FGpuAccess(*State.GroupDispatch, EGpuUse::IndirectRead)};
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, Found);
}

void LVulkanSceneGroupsLibrary::DispatchCamera(FVulkanScenePass& Pass)
{
    vkCmdDispatchIndirect(Pass.Commands, Pass.State->GroupDispatch->Buffer, offsetof(FGroupDispatches, Camera));
}

void LVulkanSceneGroupsLibrary::DispatchShadows(FVulkanScenePass& Pass)
{
    vkCmdDispatchIndirect(Pass.Commands, Pass.State->GroupDispatch->Buffer, offsetof(FGroupDispatches, Shadows));
}
