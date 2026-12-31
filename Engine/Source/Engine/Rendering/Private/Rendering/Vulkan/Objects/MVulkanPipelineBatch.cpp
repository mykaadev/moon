#include "Rendering/Vulkan/Objects/MVulkanPipelineBatch.h"

#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

MVulkanPipelineBatch::MVulkanPipelineBatch(const MVulkanDevice& InDevice, VkPipelineLayout InLayout, TArray<FPipelineDesc> InDescs, int32 WorkerCount)
    : Device(InDevice), Layout(InLayout), Descs(MoveTemp(InDescs)), Threads(WorkerCount)
{
    for (int32 Index = 0; Index < Descs.Num(); ++Index)
    {
        Made.Add(TResult<VkPipeline>(static_cast<VkPipeline>(VK_NULL_HANDLE)));
    }
    Job = Threads.Start(Descs.Num(), 1, [this](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            ENGINE_TRACE_SCOPE("Pipelines.Make");
            Made[Index] = LVulkanPipelinesLibrary::Create(Device, Descs[Index], Descs[Index].Spirv, Layout);
        }
    });
}

MVulkanPipelineBatch::~MVulkanPipelineBatch()
{
    Threads.Wait(Job);
    for (const TResult<VkPipeline>& Result : Made)
    {
        if (Result.IsOk())
        {
            vkDestroyPipeline(Device.GetDevice(), Result.GetValue(), nullptr);
        }
    }
}

bool MVulkanPipelineBatch::IsDone() const
{
    return MJobSystem::IsDone(Job);
}

TResult<TArray<VkPipeline>> MVulkanPipelineBatch::Take()
{
    Threads.Wait(Job);
    TArray<VkPipeline> Taken;
    for (const TResult<VkPipeline>& Result : Made)
    {
        ENGINE_RETURN_IF_ERROR(Result);
        Taken.Add(Result.GetValue());
    }
    Made.Clear();
    return Taken;
}
