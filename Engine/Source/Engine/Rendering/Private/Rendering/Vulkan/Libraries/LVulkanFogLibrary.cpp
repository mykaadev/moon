#include "Rendering/Vulkan/Libraries/LVulkanFogLibrary.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanCloudsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSkyLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

// How many 1/e losses leave a fiftieth of the light, as visibility is defined
static constexpr float LossesToVisibility = 3.912f;

// The least visibility and height of a fog, in centimeters
static constexpr float LeastVisibility = 100.0f;
static constexpr float LeastHeight = 10.0f;

bool LVulkanFogLibrary::IsDrawn(const FDrawScene& Scene)
{
    return Scene.View.Fog.IsSet() && LVulkanSkyLibrary::ShowsAir(Scene);
}

void LVulkanFogLibrary::Record(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
{
    const FSceneView& View = Pass.Scene->View;
    const bool bHaze = View.Sky.IsSet() && View.Sky.GetValue().bFadeDistance;
    if (!LVulkanSkyLibrary::ShowsAir(*Pass.Scene) || (!bHaze && !View.Fog.IsSet() && !LVulkanCloudsLibrary::IsDrawn(*Pass.Scene)))
    {
        return;
    }
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Fog");
    const FGpuAccess Seen[] = {
        FGpuAccess(*Pass.Images->Depth, EGpuUse::ShaderRead), FGpuAccess(*Pass.State->Exposure, EGpuUse::ShaderRead)};
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Seen);
    FFogConstants Constants = GetConstants(Pass);
    if (View.Fog.IsSet() && View.Fog.GetValue().bLightShafts && Shadows.bDrawn)
    {
        RecordShafts(Pass, Constants);
    }
    FVulkanImage& Light = *Pass.Images->Light;
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(Light, EGpuUse::ColorTarget));
    LVulkanSceneDrawsLibrary::DrawOver(Pass, Light, EScenePipeline::Fog, Constants, true);
}

FFogConstants LVulkanFogLibrary::GetConstants(const FVulkanScenePass& Pass)
{
    const FSceneView& View = Pass.Scene->View;
    const FVector2 Size = Pass.GetViewSize();
    FFogConstants Constants = View.Fog.IsSet() ? GetFogAlone(View.Fog.GetValue()) : FFogConstants();
    Constants.Scene = Pass.GetSlot().Constants->Address;
    Constants.Exposure = Pass.State->Exposure->Address;
    Constants.Forward = Pass.Forward;
    Constants.Depth = Pass.Images->Depth->TextureIndex;
    Constants.Right = View.GetPictureRight(Size);
    Constants.Up = View.GetPictureUp(Size);
    Constants.NearClip = LMathLibrary::Max(View.NearClip, 0.01f);
    if (View.Sky.IsSet())
    {
        const FRenderSky& Sky = View.Sky.GetValue();
        Constants.SkyView = Sky.bFadeDistance ? Pass.State->SkyView->TextureIndex : 0;
        Constants.SunLight = FVector(View.SunLight.R, View.SunLight.G, View.SunLight.B);
        Constants.Height = LVulkanSkyLibrary::GetHeight(Sky);
        Constants.PlanetRadius = Sky.PlanetRadius;
        Constants.AirDensity = Sky.AirDensity;
        Constants.Haze = Sky.Haze;
        Constants.Transmittance = Pass.State->SkyTransmittance->TextureIndex;
    }
    return Constants;
}

FFogConstants LVulkanFogLibrary::GetFogAlone(const FRenderFog& Fog)
{
    FFogConstants Constants;
    Constants.FogColor = FVector(Fog.Color.R, Fog.Color.G, Fog.Color.B);
    Constants.FogLoss = LossesToVisibility / LMathLibrary::Max(Fog.Visibility, LeastVisibility);
    Constants.FogAbove = Fog.Above;
    Constants.FogHeight = LMathLibrary::Max(Fog.Height, LeastHeight);
    Constants.Glow = Fog.bLightShafts ? 1 : 0;
    return Constants;
}

void LVulkanFogLibrary::RecordShafts(FVulkanScenePass& Pass, FFogConstants& Constants)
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
    LVulkanShadowsLibrary::AddReadAccesses(Pass, Marched, MarchedCount);
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, TArrayView<const FGpuAccess>(Marched, MarchedCount));
    LVulkanSceneDrawsLibrary::DrawOver(Pass, *Images.MarchedShafts, EScenePipeline::FogMarch, Constants, false);

    const FGpuAccess Smoothed[] = {
        FGpuAccess(*Images.MarchedShafts, EGpuUse::ShaderRead), FGpuAccess(*Images.Shafts, EGpuUse::ColorTarget)};
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Smoothed);
    Constants.Shafts = Images.MarchedShafts->TextureIndex;
    LVulkanSceneDrawsLibrary::DrawOver(Pass, *Images.Shafts, EScenePipeline::FogSmooth, Constants, false);

    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(*Images.Shafts, EGpuUse::ShaderRead));
    Constants.Shafts = Images.Shafts->TextureIndex;
}
