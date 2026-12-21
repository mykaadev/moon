#include "Rendering/Vulkan/Library/FVulkanFog.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanClouds.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/Library/FVulkanShadows.h"
#include "Rendering/Vulkan/Library/FVulkanSky.h"
#include "Rendering/Vulkan/MGpuZone.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

// How many 1/e losses leave a fiftieth of the light, as visibility is defined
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
    if (!FVulkanSky::ShowsAir(*Pass.Scene) || (!bHaze && !View.Fog.IsSet() && !FVulkanClouds::IsDrawn(*Pass.Scene)))
    {
        return;
    }
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Fog");
    const FGpuAccess Seen[] = {
        FGpuAccess(*Pass.Images->Depth, EGpuUse::ShaderRead), FGpuAccess(*Pass.State->Exposure, EGpuUse::ShaderRead)};
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, Seen);
    FFogConstants Constants = GetConstants(Pass);
    if (View.Fog.IsSet() && View.Fog.GetValue().bLightShafts && Shadows.bDrawn)
    {
        RecordShafts(Pass, Constants);
    }
    FVulkanImage& Light = *Pass.Images->Light;
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, FGpuAccess(Light, EGpuUse::ColorTarget));
    FVulkanSceneDraws::DrawOver(Pass, Light, EScenePipeline::Fog, Constants, true);
}

FFogConstants FVulkanFog::GetConstants(const FVulkanScenePass& Pass)
{
    const FSceneView& View = Pass.Scene->View;
    const FVector2 Size = Pass.GetViewSize();
    FFogConstants Constants;
    Constants.Scene = Pass.GetSlot().Constants->Address;
    Constants.Exposure = Pass.State->Exposure->Address;
    Constants.Forward = View.GetForward();
    Constants.Depth = Pass.Images->Depth->TextureIndex;
    Constants.Right = View.GetPictureRight(Size);
    Constants.Up = View.GetPictureUp(Size);
    Constants.NearClip = FMath::Max(View.NearClip, 0.01f);
    if (View.Fog.IsSet())
    {
        const FRenderFog& Fog = View.Fog.GetValue();
        Constants.FogColor = FVector(Fog.Color.R, Fog.Color.G, Fog.Color.B);
        Constants.FogLoss = LossesToVisibility / FMath::Max(Fog.Visibility, LeastVisibility);
        Constants.FogAbove = Fog.Above;
        Constants.FogHeight = FMath::Max(Fog.Height, LeastHeight);
        Constants.Glow = Fog.bLightShafts ? 1 : 0;
    }
    if (View.Sky.IsSet())
    {
        const FRenderSky& Sky = View.Sky.GetValue();
        Constants.SkyView = Sky.bFadeDistance ? Pass.State->SkyView->TextureIndex : 0;
        Constants.SunLight = FVector(View.SunLight.R, View.SunLight.G, View.SunLight.B);
        Constants.Height = FVulkanSky::GetHeight(Sky);
        Constants.PlanetRadius = Sky.PlanetRadius;
        Constants.AirDensity = Sky.AirDensity;
        Constants.Haze = Sky.Haze;
        Constants.Transmittance = Pass.State->SkyTransmittance->TextureIndex;
    }
    return Constants;
}

void FVulkanFog::RecordShafts(FVulkanScenePass& Pass, FFogConstants& Constants)
{
    FVulkanSceneImages& Images = *Pass.Images;
    if (!Images.Shafts.IsValid())
    {
        const VkExtent2D Half = VkExtent2D((Pass.Size.width + 1) / 2, (Pass.Size.height + 1) / 2);
        Images.MarchedShafts =
            Pass.Device->MakeTarget(Half, MVulkanScenePipelines::FogShaftsFormat, "Light shafts");
        Images.Shafts = Pass.Device->MakeTarget(Half, MVulkanScenePipelines::FogShaftsFormat, "Light shafts");
    }
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.LightShafts");
    FGpuAccess Marched[3] = {FGpuAccess(*Images.MarchedShafts, EGpuUse::ColorTarget)};
    int32 MarchedCount = 1;
    FVulkanShadows::AddReadAccesses(Pass, Marched, MarchedCount);
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, TArrayView<const FGpuAccess>(Marched, MarchedCount));
    FVulkanSceneDraws::DrawOver(Pass, *Images.MarchedShafts, EScenePipeline::FogMarch, Constants, false);

    const FGpuAccess Smoothed[] = {
        FGpuAccess(*Images.MarchedShafts, EGpuUse::ShaderRead), FGpuAccess(*Images.Shafts, EGpuUse::ColorTarget)};
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, Smoothed);
    Constants.Shafts = Images.MarchedShafts->TextureIndex;
    FVulkanSceneDraws::DrawOver(Pass, *Images.Shafts, EScenePipeline::FogSmooth, Constants, false);

    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, FGpuAccess(*Images.Shafts, EGpuUse::ShaderRead));
    Constants.Shafts = Images.Shafts->TextureIndex;
}
