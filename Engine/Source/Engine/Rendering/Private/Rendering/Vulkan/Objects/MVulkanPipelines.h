#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Objects/MVulkanPipelineBatch.h"

#include <volk.h>

// Pipelines that are described at once, made together when the first of them is needed, and made again when a shader reloads. Each kind says in
// its constructor what it has, through TVulkanPipelines
class MVulkanPipelines
{
public: // Functions
    /** Destroys the pipelines and their layout; the GPU must be done with them */
    virtual ~MVulkanPipelines();

    MVulkanPipelines(const MVulkanPipelines&) = delete;
    MVulkanPipelines& operator=(const MVulkanPipelines&) = delete;

    /** Makes every pipeline, on all threads, unless that is done */
    [[nodiscard]] TResult<void> Make();

    /** Whether the pipelines are made */
    [[nodiscard]] bool IsMade() const { return bMade; }

    /** Gives the bound pipeline its Constants, one of the structs its shader reads */
    template <typename ConstantsType>
    void PushConstants(VkCommandBuffer Commands, const ConstantsType& Constants) const
    {
        static_assert(sizeof(ConstantsType) <= PushConstantBytes, "The layout takes no more bytes of push constants.");
        vkCmdPushConstants(Commands, Layout, PushStages, 0, sizeof(ConstantsType), &Constants);
    }

    /** Whether a pipeline is made from the shader Name */
    [[nodiscard]] bool Uses(FStringView Name) const;

    /** Starts to make every pipeline of the shader Name again, from Spirv. The old ones draw until TakeReloaded finds the new ones ready */
    void Reload(FStringView Name, TArray<uint32> Spirv);

    /** Uses what Reload started once it is ready, one shader for each call, and gives the shader's name. An error is logged and keeps the old
     * pipelines. Call it each frame */
    [[nodiscard]] TOptional<FString> TakeReloaded();

    /** The format of an image of light */
    static constexpr VkFormat LightFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

    /** The bytes of push constants the layout takes */
    static constexpr uint32 PushConstantBytes = 128;

protected: // Types
    // A shader file's name without extension, and its SPIR-V built into the program
    struct FShaderCode final
    {
        /** Constructor */
        FShaderCode(const char* InName, TArrayView<const uint32> InSpirv, bool bInAsksWind = false)
            : Name(InName)
            , Spirv(InSpirv)
            , bAsksWind(bInAsksWind)
        {
        }

        /** The file's name */
        const char* Name = "";

        /** Its SPIR-V */
        TArrayView<const uint32> Spirv;

        /** Whether it asks for the wind */
        bool bAsksWind = false;
    };

protected: // Functions
    /** Constructor, for Count pipelines */
    MVulkanPipelines(class MVulkanDevice& InDevice, int32 Count);

    /** Makes the layout that the pipelines share */
    [[nodiscard]] TResult<void> CreateLayout();

    /** Describes the pipeline Index, made from Shader and named Label */
    FPipelineDesc& AddAt(int32 Index, const char* Label, const FShaderCode& Shader);

    /** Makes one more pipeline at once, after those that Make makes. What Desc points at must live as long as this */
    [[nodiscard]] TResult<void> AddMade(const FPipelineDesc& Desc);

    /** Binds the pipeline Index with the texture array, for drawing or for compute; bWindBlows for a view with something that sways */
    void BindAt(VkCommandBuffer Commands, int32 Index, bool bWindBlows) const;

    /** How the pipeline Index is made */
    [[nodiscard]] const FPipelineDesc& GetDescAt(int32 Index) const { return Entries[Index]->Desc; }

    /** The device */
    [[nodiscard]] class MVulkanDevice& GetDevice() const { return Device; }

    /** The layout that the pipelines share */
    [[nodiscard]] VkPipelineLayout GetLayout() const { return Layout; }

private: // Types
    // How a pipeline is made, and the pipeline
    struct FEntry final
    {
        /** How it is made */
        FPipelineDesc Desc;

        /** The pipeline */
        VkPipeline Handle = VK_NULL_HANDLE;

        /** The same for views with something that sways; null when it does not ask for the wind */
        VkPipeline WindHandle = VK_NULL_HANDLE;
    };

    // A shader that changed while the program runs
    struct FReload final
    {
        /** The shader file's name, and its new SPIR-V */
        FString Name;
        TArray<uint32> Spirv;

        /** Where its pipelines go */
        TArray<VkPipeline*> Targets;

        /** The pipelines, which end before the SPIR-V they are made from; none before its turn */
        TUniquePtr<MVulkanPipelineBatch> Batch;
    };

private: // Functions
    /** Adds how the pipeline of Entry is made to OutDescs, and where it goes to OutHandles: twice for one that asks for the wind */
    static void AddMakings(FEntry& Entry, TArray<FPipelineDesc>& OutDescs, TArray<VkPipeline*>& OutHandles);

    /** Starts to make the pipelines of Reload; an error when it reads other structs than this program fills */
    [[nodiscard]] TResult<void> StartReload(FReload& Reload);

private: // Variables
    /** The stages that read push constants */
    static constexpr VkShaderStageFlags PushStages =
        VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;

    /** The device */
    class MVulkanDevice& Device;

    /** The layout every pipeline shares */
    VkPipelineLayout Layout = VK_NULL_HANDLE;

    /** The pipelines; each stays where it is, as reloads point at them */
    TArray<TUniquePtr<FEntry>> Entries;

    /** The shaders that changed, the oldest first. Only the first is being made */
    TArray<TUniquePtr<FReload>> Reloads;

    /** Whether Make has made them */
    bool bMade = false;
};
