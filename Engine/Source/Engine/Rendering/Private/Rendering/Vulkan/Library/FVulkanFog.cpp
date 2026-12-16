#include "Rendering/Vulkan/Library/FVulkanFog.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/Library/FVulkanSky.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

// How many times a length of fog takes 1/e of the light until a fiftieth is left, as visibility is defined
static constexpr float LossesToVisibility = 3.912f;

// The least visibility and height of a fog, in centimeters
static constexpr float LeastVisibility = 100.0f;
static constexpr float LeastHeight = 10.0f;

bool FVulkanFog::IsDrawn(const FDrawScene& Scene)
{
    return Scene.View.Fog.IsSet() && FVulkanSky::ShowsAir(Scene);
}

void FVulkanFog::Record(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
{
    const FSceneView& View = Pass.Scene->View;
    const bool bHaze = View.Sky.IsSet() && View.Sky.GetValue().bFadeDistance;
    if (!FVulkanSky::ShowsAir(*Pass.Scene) || (!bHaze && !View.Fog.IsSet()))
    {
        return;
    }
    Pass.Frames->BeginZone(Pass.Commands, "GPU.Fog");
    const FGpuAccess Seen[] = {{.Image = Pass.Images->Depth.Get(), .Use = EGpuUse::ShaderRead},
        {.Buffer = Pass.State->Exposure.Get(), .Use = EGpuUse::ShaderRead}};
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, Seen);
    FFogConstants Constants = GetConstants(Pass);
    if (View.Fog.IsSet() && View.Fog.GetValue().bLightShafts && Shadows.CascadeCount > 0)
    {
        RecordShafts(Pass, Shadows, Constants);
    }
    const FGpuAccess Drawn[] = {{.Image = Pass.Images->Light.Get(), .Use = EGpuUse::ColorTarget}};
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, Drawn);
    FVulkanSceneDraws::DrawOver(Pass, *Pass.Images->Light, EScenePipeline::Fog, &Constants, sizeof(Constants), true);
    Pass.Frames->EndZone(Pass.Commands);
}

FFogConstants FVulkanFog::GetConstants(const FVulkanScenePass& Pass)
{
    const FSceneView& View = Pass.Scene->View;
    const FVector2 Shown = View.GetShownSize({static_cast<float>(Pass.Size.width), static_cast<float>(Pass.Size.height)}, 1.0f);
    const FVector Forward = View.Rotation.RotateVector(FVector::Forward());
    const FVector Right = View.Rotation.RotateVector(FVector::Right()) * (Shown.X * 0.5f);
    const FVector Up = View.Rotation.RotateVector(FVector::Up()) * (Shown.Y * 0.5f);
    FFogConstants Constants{
        .Scene = Pass.GetSlot().Constants->Address,
        .Exposure = Pass.State->Exposure->Address,
        .Forward = {Forward.X, Forward.Y, Forward.Z},
        .Depth = Pass.Images->Depth->TextureIndex,
        .Right = {Right.X, Right.Y, Right.Z},
        .Up = {Up.X, Up.Y, Up.Z},
        .NearClip = FMath::Max(View.NearClip, 0.01f),
    };
    if (View.Fog.IsSet())
    {
        const FRenderFog& Fog = View.Fog.GetValue();
        Constants.FogColor[0] = Fog.Color.R;
        Constants.FogColor[1] = Fog.Color.G;
        Constants.FogColor[2] = Fog.Color.B;
        Constants.FogLoss = LossesToVisibility / FMath::Max(Fog.Visibility, LeastVisibility);
        Constants.FogAbove = Fog.Above;
        Constants.FogHeight = FMath::Max(Fog.Height, LeastHeight);
        Constants.Glow = Fog.bLightShafts ? 1 : 0;
    }
    if (View.Sky.IsSet())
    {
        const FRenderSky& Sky = View.Sky.GetValue();
        Constants.SkyView = Sky.bFadeDistance ? Pass.State->SkyView->TextureIndex : 0;
        Constants.SunLight[0] = View.SunLight.R;
        Constants.SunLight[1] = View.SunLight.G;
        Constants.SunLight[2] = View.SunLight.B;
        Constants.Height = FVulkanSky::GetHeight(Sky);
        Constants.PlanetRadius = Sky.PlanetRadius;
        Constants.AirDensity = Sky.AirDensity;
        Constants.Haze = Sky.Haze;
        Constants.Transmittance = Pass.State->SkyTransmittance->TextureIndex;
    }
    return Constants;
}

void FVulkanFog::RecordShafts(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, FFogConstants& Constants)
{
    FVulkanSceneImages& Images = *Pass.Images;
    if (!Images.Shafts.IsValid())
    {
        Images.MarchedShafts = MakeShafts(Pass);
        Images.Shafts = MakeShafts(Pass);
    }
    Pass.Frames->BeginZone(Pass.Commands, "GPU.LightShafts");
    const FGpuAccess Marched[] = {{.Image = Shadows.Map, .Use = EGpuUse::ShaderRead},
        {.Image = Images.MarchedShafts.Get(), .Use = EGpuUse::ColorTarget}};
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, Marched);
    FVulkanSceneDraws::DrawOver(Pass, *Images.MarchedShafts, EScenePipeline::FogMarch, &Constants, sizeof(Constants), false);

    const FGpuAccess Smoothed[] = {{.Image = Images.MarchedShafts.Get(), .Use = EGpuUse::ShaderRead},
        {.Image = Images.Shafts.Get(), .Use = EGpuUse::ColorTarget}};
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, Smoothed);
    Constants.Shafts = Images.MarchedShafts->TextureIndex;
    FVulkanSceneDraws::DrawOver(Pass, *Images.Shafts, EScenePipeline::FogSmooth, &Constants, sizeof(Constants), false);

    const FGpuAccess Read[] = {{.Image = Images.Shafts.Get(), .Use = EGpuUse::ShaderRead}};
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, Read);
    Constants.Shafts = Images.Shafts->TextureIndex;
    Pass.Frames->EndZone(Pass.Commands);
}

TUniquePtr<FVulkanImage> FVulkanFog::MakeShafts(FVulkanScenePass& Pass)
{
    TResult<TUniquePtr<FVulkanImage>> Image = Pass.Device->CreateImage((Pass.Size.width + 1) / 2, (Pass.Size.height + 1) / 2,
        MVulkanScenePipelines::FogShaftsFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "Light shafts");
    ENGINE_CHECKF(Image.IsOk(), "{}", Image.GetError().Message);
    TUniquePtr<FVulkanImage> Made = Image.StealValue();
    Pass.Device->AddTexture(*Made);
    return Made;
}
