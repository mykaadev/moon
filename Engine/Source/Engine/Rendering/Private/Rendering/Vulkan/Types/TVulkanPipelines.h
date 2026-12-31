#pragma once

#include "Rendering/Vulkan/Objects/MVulkanPipelines.h"

// Pipelines that EnumType names, whose last value is Count. A kind of its own describes each of them in its constructor
template <typename EnumType>
class TVulkanPipelines : public MVulkanPipelines
{
public: // Functions
    /** Binds Pipeline with the texture array, for drawing or for compute; bWindBlows for a view with something that sways */
    void Bind(VkCommandBuffer Commands, EnumType Pipeline, bool bWindBlows = false) const { BindAt(Commands, static_cast<int32>(Pipeline), bWindBlows); }

protected: // Functions
    /** Constructor */
    explicit TVulkanPipelines(class MVulkanDevice& InDevice)
        : MVulkanPipelines(InDevice, static_cast<int32>(EnumType::Count))
    {
    }

    /** Describes Pipeline, made from Shader and named Label */
    FPipelineDesc& Add(EnumType Pipeline, const char* Label, const FShaderCode& Shader) { return AddAt(static_cast<int32>(Pipeline), Label, Shader); }

    /** The same for a pipeline whose shader makes its own vertices, drawn into Color */
    FPipelineDesc& AddFullScreen(EnumType Pipeline, const char* Label, const FShaderCode& Shader, VkFormat Color)
    {
        FPipelineDesc& Desc = Add(Pipeline, Label, Shader);
        Desc.Fragment = "FragmentMain";
        Desc.Color = Color;
        return Desc;
    }

    /** The same for a compute pipeline that starts at Entry */
    FPipelineDesc& AddCompute(EnumType Pipeline, const char* Label, const FShaderCode& Shader, const char* Entry)
    {
        FPipelineDesc& Desc = Add(Pipeline, Label, Shader);
        Desc.Compute = Entry;
        return Desc;
    }

    /** How Pipeline is made */
    [[nodiscard]] const FPipelineDesc& GetDesc(EnumType Pipeline) const { return GetDescAt(static_cast<int32>(Pipeline)); }
};
