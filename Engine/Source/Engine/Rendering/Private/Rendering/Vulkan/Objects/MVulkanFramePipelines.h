#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Types/TVulkanPipelines.h"

/** The pipelines that any frame may need: those of 2D scenes, and the post processes */
enum class EFramePipeline : uint8
{
    /** The bumps of the sprites of a 2D scene, and its lights, added up in a picture; one for flat sprites and one for bumps. Then how thick its
     * fog is at each height, in the same picture */
    SpriteBumps,
    FlatLights,
    FlatLightsOnBumps,
    FlatFog,

    /** 2D sprites drawn over what is there, those whose light is added to it, both behind fog, and 2D layers added up */
    Sprites,
    AddedSprites,
    FoggedSprites,
    FoggedAddedSprites,
    SpriteLayers,

    /** The ways that 2D sprites face, for the view that shows them */
    SpriteNormals,

    /** Water drawn among them, over a copy of what is there, and its waves as bumps */
    FlatWater,
    FlatWaterBumps,

    /** Grids of tiles drawn among them, also behind fog, their layers added up, the ways that they face, and their bumps */
    Tiles,
    FoggedTiles,
    TileLayers,
    TileNormals,
    TileBumps,

    /** The post processes' last image over the target */
    PostComposite,

    /** How many pipelines there are; not a pipeline */
    Count,
};

// The pipelines that any frame may need, made as the program starts. They ask the GPU only for what the engine itself needs
class MVulkanFramePipelines final : public TVulkanPipelines<EFramePipeline>
{
public: // Functions
    /** Every pipeline, made for InDevice */
    [[nodiscard]] static TResult<TUniquePtr<MVulkanFramePipelines>> Create(class MVulkanDevice& InDevice);

    /** Makes the pipeline of a pass after the tonemap, numbered by how many came before it */
    TResult<void> AddPostProcess(const struct FPostProcessDesc& Desc);

    /** Binds the post process Index with the texture array */
    void BindPostProcess(VkCommandBuffer Commands, int32 Index) const { BindAt(Commands, static_cast<int32>(EFramePipeline::Count) + Index, false); }

    /** How many post processes there are */
    [[nodiscard]] int32 GetPostProcessCount() const { return PostProcesses.Num(); }

    /** Whether the post process Index reads the scene's depth */
    [[nodiscard]] bool ReadsDepth(int32 Index) const { return PostProcesses[Index]->bReadsDepth; }

    /** Of the bumps of sprites: how far each tilts to the right and down on the picture */
    static constexpr VkFormat BumpFormat = VK_FORMAT_R16G16_SFLOAT;

private: // Types
    // A pass a module added after the tonemap, with the names its description points at
    struct FPostProcessPass final
    {
        /** The shader file's name, the pipeline's name and its fragment entry point */
        FString Shader;
        FString Label;
        FString Fragment;

        /** Whether it reads the scene's depth */
        bool bReadsDepth = false;
    };

private: // Functions
    /** Describes every pipeline */
    explicit MVulkanFramePipelines(class MVulkanDevice& InDevice);

private: // Variables
    /** The passes modules added after the tonemap, by the index their runs name */
    TArray<TUniquePtr<FPostProcessPass>> PostProcesses;
};
