#include "Rendering/Vulkan/Objects/MVulkanFramePipelines.h"

#include "Rendering/Libraries/LShaderLayoutLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Types/FPostProcessDesc.h"
#include "Rendering/Types/FPostProcessScene.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include "Shaders/FlatLight.layout.h"
#include "Shaders/FlatLight.spv.h"
#include "Shaders/FlatWater.layout.h"
#include "Shaders/FlatWater.spv.h"
#include "Shaders/PostComposite.layout.h"
#include "Shaders/PostComposite.spv.h"
#include "Shaders/Sprite.spv.h"
#include "Shaders/Tiles.layout.h"
#include "Shaders/Tiles.spv.h"

// They ask for no more than the base features of MVulkanDevice give, as a GPU that cannot draw 3D runs them too
static constexpr EShaderCapability BaseCapabilities[] = {EShaderCapability::Shader, EShaderCapability::ImageQuery, EShaderCapability::DrawParameters,
    EShaderCapability::NonUniform, EShaderCapability::RuntimeDescriptorArray, EShaderCapability::NonUniformImages, EShaderCapability::BufferAddresses};
static_assert(LShaderLayoutLibrary::AsksOnly(BaseCapabilities, FlatLightSpirv, FlatWaterSpirv, PostCompositeSpirv, SpriteSpirv, TilesSpirv));

// Each struct the shaders read places its fields where they do
static_assert(LShaderLayoutLibrary::Matches<FPostProcessInput>(PostCompositeLayout, "FPostProcessInput"));
static_assert(LShaderLayoutLibrary::Matches<FPostProcessScene>(PostCompositeLayout, "FPostProcessScene"));
static_assert(LShaderLayoutLibrary::Matches<FFlatLightConstants>(FlatLightLayout, "FFlatLightConstants"));
static_assert(LShaderLayoutLibrary::Matches<FDrawFlatLight>(FlatLightLayout, "FFlatLight"));
static_assert(LShaderLayoutLibrary::Matches<FFlatWaterConstants>(FlatWaterLayout, "FFlatWaterConstants"));
static_assert(LShaderLayoutLibrary::Matches<FTileConstants>(TilesLayout, "FTileConstants"));
static_assert(LShaderLayoutLibrary::Matches<FDrawTileChunk>(TilesLayout, "FTileChunk"));

TResult<TUniquePtr<MVulkanFramePipelines>> MVulkanFramePipelines::Create(MVulkanDevice& InDevice)
{
    TUniquePtr<MVulkanFramePipelines> Pipelines(new MVulkanFramePipelines(InDevice));
    ENGINE_RETURN_IF_ERROR(Pipelines->CreateLayout());
    ENGINE_RETURN_IF_ERROR(Pipelines->Make());
    return Pipelines;
}

MVulkanFramePipelines::MVulkanFramePipelines(MVulkanDevice& InDevice)
    : TVulkanPipelines(InDevice)
{
    static constexpr VkFormat Target = MVulkanFrames::ColorFormat;
    AddFullScreen(EFramePipeline::PostComposite, "Post processes", FShaderCode("PostComposite", PostCompositeSpirv), Target).Blend = EBlend::Over;

    for (const bool bBumps : {false, true})
    {
        FPipelineDesc& FlatLights = AddFullScreen(bBumps ? EFramePipeline::FlatLightsOnBumps : EFramePipeline::FlatLights,
            bBumps ? "Lights on bumps of a 2D scene" : "Lights of a 2D scene", FShaderCode("FlatLight", FlatLightSpirv), LightFormat);
        FlatLights.Fragment = bBumps ? "FragmentOnBumps" : "FragmentMain";
        FlatLights.Blend = EBlend::Add;
        FlatLights.bStrip = true;
    }
    FPipelineDesc& Fog = AddFullScreen(EFramePipeline::FlatFog, "Heights of the fog of a 2D scene", FShaderCode("FlatLight", FlatLightSpirv), LightFormat);
    Fog.Fragment = "FragmentFog";
    Fog.Blend = EBlend::Add;
    Fog.bStrip = true;

    const FShaderCode Sprite = FShaderCode("Sprite", SpriteSpirv);
    FPipelineDesc& Sprites = AddFullScreen(EFramePipeline::Sprites, "Sprites", Sprite, Target);
    Sprites.Input = EVertexInput::Sprite;
    Sprites.Blend = EBlend::AlphaOver;
    FPipelineDesc& Added = AddFullScreen(EFramePipeline::AddedSprites, "Sprites that add light", Sprite, Target);
    Added.Input = EVertexInput::Sprite;
    Added.Blend = EBlend::AlphaAdd;
    for (const bool bAdds : {false, true})
    {
        FPipelineDesc& Fogged = AddFullScreen(bAdds ? EFramePipeline::FoggedAddedSprites : EFramePipeline::FoggedSprites,
            bAdds ? "Sprites that add light in fog" : "Sprites in fog", Sprite, Target);
        Fogged.Fragment = "FragmentInFog";
        Fogged.Input = EVertexInput::Sprite;
        Fogged.Blend = bAdds ? EBlend::AlphaAdd : EBlend::AlphaOver;
    }
    FPipelineDesc& Layers = AddFullScreen(EFramePipeline::SpriteLayers, "Sprites' layers", Sprite, Target);
    Layers.Fragment = "FragmentLayers";
    Layers.Input = EVertexInput::Sprite;
    Layers.Blend = EBlend::AlphaAdd;
    FPipelineDesc& Normals = AddFullScreen(EFramePipeline::SpriteNormals, "Normals of sprites", Sprite, Target);
    Normals.Fragment = "FragmentNormals";
    Normals.Input = EVertexInput::Sprite;
    Normals.Blend = EBlend::AlphaOver;
    FPipelineDesc& Bumps = AddFullScreen(EFramePipeline::SpriteBumps, "Bumps of sprites", Sprite, BumpFormat);
    Bumps.Fragment = "FragmentBumps";
    Bumps.Input = EVertexInput::Sprite;
    Bumps.Blend = EBlend::AlphaOver;

    const FShaderCode Water = FShaderCode("FlatWater", FlatWaterSpirv);
    FPipelineDesc& Waters = AddFullScreen(EFramePipeline::FlatWater, "Water of a 2D scene", Water, Target);
    Waters.Input = EVertexInput::Sprite;
    Waters.Blend = EBlend::AlphaOver;
    FPipelineDesc& Waves = AddFullScreen(EFramePipeline::FlatWaterBumps, "Bumps of the water of a 2D scene", Water, BumpFormat);
    Waves.Fragment = "FragmentBumps";
    Waves.Input = EVertexInput::Sprite;
    Waves.Blend = EBlend::AlphaOver;

    // Each draws tiles as the pipeline of the sprites beside them draws those
    const FShaderCode Tile = FShaderCode("Tiles", TilesSpirv);
    const auto AddTiles = [&](EFramePipeline Which, const char* Label, const char* Fragment, VkFormat Format, EBlend Blend)
    {
        FPipelineDesc& Tiles = AddFullScreen(Which, Label, Tile, Format);
        Tiles.Fragment = Fragment;
        Tiles.Blend = Blend;
        Tiles.bStrip = true;
    };
    AddTiles(EFramePipeline::Tiles, "Tiles", "FragmentMain", Target, EBlend::AlphaOver);
    AddTiles(EFramePipeline::FoggedTiles, "Tiles in fog", "FragmentInFog", Target, EBlend::AlphaOver);
    AddTiles(EFramePipeline::TileLayers, "Tiles' layers", "FragmentLayers", Target, EBlend::AlphaAdd);
    AddTiles(EFramePipeline::TileNormals, "Normals of tiles", "FragmentNormals", Target, EBlend::AlphaOver);
    AddTiles(EFramePipeline::TileBumps, "Bumps of tiles", "FragmentBumps", BumpFormat, EBlend::AlphaOver);
}

TResult<void> MVulkanFramePipelines::AddPostProcess(const FPostProcessDesc& Desc)
{
    if (Desc.Spirv.IsEmpty())
    {
        return MakeError("The post process {} has no SPIR-V.", Desc.Name.GetText());
    }
    TUniquePtr<FPostProcessPass> Post = MakeUnique<FPostProcessPass>();
    Post->Shader = Desc.Shader;
    Post->Label = Desc.Label.IsEmpty() ? FString(Desc.Name.GetText()) : Desc.Label;
    Post->Fragment = Desc.Fragment;
    Post->bReadsDepth = Desc.bReadsDepth;

    // Drawn over a whole image of the target's format, each pixel replaced
    FPipelineDesc Pipeline;
    Pipeline.Shader = Post->Shader.GetCStr();
    Pipeline.Spirv = Desc.Spirv;
    Pipeline.Fragment = Post->Fragment.GetCStr();
    Pipeline.Color = MVulkanFrames::ColorFormat;
    Pipeline.Label = Post->Label.GetCStr();
    if (const TResult<void> Made = AddMade(Pipeline); Made.IsError())
    {
        return MakeError("Cannot make the post process {}: {}", Desc.Name.GetText(), Made.GetError().Message);
    }
    PostProcesses.Add(MoveTemp(Post));
    return {};
}
