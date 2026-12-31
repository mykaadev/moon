#include "Rendering/Vulkan/Objects/MVulkanPipelines.h"

#include "Core/Jobs/Objects/MJobSystem.h"
#include "Rendering/Types/FShaderStructs.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

static constexpr FLogCategory LogPipelines = FLogCategory("Rendering");

MVulkanPipelines::MVulkanPipelines(MVulkanDevice& InDevice, int32 Count)
    : Device(InDevice)
{
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Entries.Add(MakeUnique<FEntry>());
    }
}

MVulkanPipelines::~MVulkanPipelines()
{
    Reloads.Clear();
    const VkDevice Handle = Device.GetDevice();
    for (const TUniquePtr<FEntry>& Entry : Entries)
    {
        vkDestroyPipeline(Handle, Entry->Handle, nullptr);
        vkDestroyPipeline(Handle, Entry->WindHandle, nullptr);
    }
    vkDestroyPipelineLayout(Handle, Layout, nullptr);
}

TResult<void> MVulkanPipelines::CreateLayout()
{
    const VkDescriptorSetLayout TextureLayout = Device.GetTextureLayout();
    const VkPushConstantRange PushRange = VkPushConstantRange(PushStages, 0, PushConstantBytes);
    VkPipelineLayoutCreateInfo LayoutInfo;
    LayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    LayoutInfo.setLayoutCount = 1;
    LayoutInfo.pSetLayouts = &TextureLayout;
    LayoutInfo.pushConstantRangeCount = 1;
    LayoutInfo.pPushConstantRanges = &PushRange;
    if (vkCreatePipelineLayout(Device.GetDevice(), &LayoutInfo, nullptr, &Layout) != VK_SUCCESS)
    {
        return MakeError("Cannot create the pipelines' layout.");
    }
    return {};
}

TResult<void> MVulkanPipelines::Make()
{
    if (bMade)
    {
        return {};
    }
    ENGINE_TRACE_SCOPE("Render.MakePipelines");
    TArray<FPipelineDesc> AllDescs;
    TArray<VkPipeline*> All;
    for (int32 Index = 0; Index < Entries.Num(); ++Index)
    {
        ENGINE_CHECKF(!Entries[Index]->Desc.Spirv.IsEmpty(), "The pipeline {} of this kind has no description.", Index);
        AddMakings(*Entries[Index], AllDescs, All);
    }
    const int32 WorkerCount = LMathLibrary::Min(MJobSystem::GetDefaultWorkerCount(), AllDescs.Num() - 1);
    const TResult<TArray<VkPipeline>> Created = MVulkanPipelineBatch(Device, Layout, MoveTemp(AllDescs), WorkerCount).Take();
    ENGINE_RETURN_IF_ERROR(Created);
    for (int32 Made = 0; Made < All.Num(); ++Made)
    {
        *All[Made] = Created.GetValue()[Made];
    }
    bMade = true;
    return {};
}

FPipelineDesc& MVulkanPipelines::AddAt(int32 Index, const char* Label, const FShaderCode& Shader)
{
    FPipelineDesc& Desc = Entries[Index]->Desc;
    Desc.Shader = Shader.Name;
    Desc.Spirv = Shader.Spirv;
    Desc.Label = Label;
    Desc.bAsksWind = Shader.bAsksWind;
    return Desc;
}

TResult<void> MVulkanPipelines::AddMade(const FPipelineDesc& Desc)
{
    ENGINE_CHECKF(bMade, "A pipeline is added before the others of its kind are made.");
    TResult<VkPipeline> Made = LVulkanPipelinesLibrary::Create(Device, Desc, Desc.Spirv, Layout);
    ENGINE_RETURN_IF_ERROR(Made);
    TUniquePtr<FEntry> Entry = MakeUnique<FEntry>();
    Entry->Desc = Desc;
    Entry->Handle = Made.GetValue();
    Entries.Add(MoveTemp(Entry));
    return {};
}

void MVulkanPipelines::AddMakings(FEntry& Entry, TArray<FPipelineDesc>& OutDescs, TArray<VkPipeline*>& OutHandles)
{
    OutDescs.Add(Entry.Desc);
    OutHandles.Add(&Entry.Handle);
    if (Entry.Desc.bAsksWind)
    {
        OutDescs.Emplace(Entry.Desc).bWindBlows = true;
        OutHandles.Add(&Entry.WindHandle);
    }
}

void MVulkanPipelines::BindAt(VkCommandBuffer Commands, int32 Index, bool bWindBlows) const
{
    const FEntry& Entry = *Entries[Index];
    const VkPipelineBindPoint BindPoint = Entry.Desc.Compute != nullptr ? VK_PIPELINE_BIND_POINT_COMPUTE : VK_PIPELINE_BIND_POINT_GRAPHICS;
    const VkDescriptorSet TextureSet = Device.GetTextureSet();
    vkCmdBindPipeline(Commands, BindPoint, bWindBlows && Entry.Desc.bAsksWind ? Entry.WindHandle : Entry.Handle);
    vkCmdBindDescriptorSets(Commands, BindPoint, Layout, 0, 1, &TextureSet, 0, nullptr);
}

bool MVulkanPipelines::Uses(FStringView Name) const
{
    return Entries.ContainsByPredicate([Name](const TUniquePtr<FEntry>& Entry) { return FStringView(Entry->Desc.Shader) == Name; });
}

void MVulkanPipelines::Reload(FStringView Name, TArray<uint32> Spirv)
{
    // What still waits for its turn is out of date
    for (int32 Index = Reloads.Num() - 1; Index >= 0; --Index)
    {
        if (Reloads[Index]->Name == Name && !Reloads[Index]->Batch.IsValid())
        {
            Reloads.RemoveAt(Index);
        }
    }
    TUniquePtr<FReload> Reload = MakeUnique<FReload>();
    Reload->Name = FString(Name);
    Reload->Spirv = MoveTemp(Spirv);
    Reloads.Add(MoveTemp(Reload));
}

TOptional<FString> MVulkanPipelines::TakeReloaded()
{
    // Before the first pipelines are made, there is nothing to replace
    if (!bMade || Reloads.IsEmpty())
    {
        return {};
    }

    // One shader at a time, so that they leave most cores to the program
    if (!Reloads[0]->Batch.IsValid())
    {
        const TResult<void> Started = StartReload(*Reloads[0]);
        if (Started.IsError())
        {
            LLogLibrary::Error(LogPipelines, "The shader {} did not reload: {}", Reloads[0]->Name, Started.GetError().Message);
            Reloads.RemoveAt(0);
        }
        return {};
    }
    if (!Reloads[0]->Batch->IsDone())
    {
        return {};
    }

    // Every pipeline of the file changes, or none
    const TUniquePtr<FReload> Done = MoveTemp(Reloads[0]);
    Reloads.RemoveAt(0);
    const TResult<TArray<VkPipeline>> Made = Done->Batch->Take();
    if (Made.IsError() || Made.GetValue().IsEmpty())
    {
        LLogLibrary::Error(LogPipelines, "The shader {} did not reload: {}", Done->Name,
            Made.IsError() ? FString(Made.GetError().Message) : FString("no pipeline uses it."));
        return {};
    }
    for (int32 Index = 0; Index < Done->Targets.Num(); ++Index)
    {
        Device.ReleaseLater([Handle = Device.GetDevice(), Old = *Done->Targets[Index]]
        {
            vkDestroyPipeline(Handle, Old, nullptr);
        });
        *Done->Targets[Index] = Made.GetValue()[Index];
    }
    LLogLibrary::Info(LogPipelines, "Reloaded the shader {}.", Done->Name);
    return Done->Name;
}

TResult<void> MVulkanPipelines::StartReload(FReload& Reload)
{
    TArray<FPipelineDesc> Matching;
    for (const TUniquePtr<FEntry>& Entry : Entries)
    {
        if (FStringView(Entry->Desc.Shader) == Reload.Name)
        {
            AddMakings(*Entry, Matching, Reload.Targets);
        }
    }
    if (!Matching.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(FShaderStructs(Reload.Spirv).Match(FShaderStructs(Matching[0].Spirv)));
    }
    for (FPipelineDesc& Desc : Matching)
    {
        Desc.Spirv = Reload.Spirv;
    }
    const int32 WorkerCount = LMathLibrary::Clamp(MJobSystem::GetDefaultWorkerCount() / 2, 1, LMathLibrary::Max(Matching.Num(), 1));
    Reload.Batch = MakeUnique<MVulkanPipelineBatch>(Device, Layout, MoveTemp(Matching), WorkerCount);
    return {};
}
