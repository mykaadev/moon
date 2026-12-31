#include "Rendering/Vulkan/Libraries/LVulkanCloudsLibrary.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSkyLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

// The noise images: the weather and two volumes whose layers lie eight and six across
static constexpr VkExtent2D WeatherSize = VkExtent2D(512, 512);
static constexpr uint32 ShapeTexels = 64;
static constexpr VkExtent2D ShapeSize = VkExtent2D(528, 528);
static constexpr uint32 DetailTexels = 32;
static constexpr VkExtent2D DetailSize = VkExtent2D(204, 204);

// After how many kilometers the weather of clouds of size 1 repeats, and their regions
static constexpr float WeatherRepeats = 160.0f;
static constexpr float RegionRepeats = 5200.0f;

// The image of the shadow, and how far the eye goes before its middle moves
static constexpr VkExtent2D ShadowSize = VkExtent2D(512, 512);
static constexpr float ShadowStep = 1.0f;

// The sines of two sun heights: 5 and 10 degrees
static constexpr float LowSun = 0.087f;
static constexpr float HighSun = 0.174f;

// The share of light that comes through a closed cover, in the mean
static constexpr float CoveredLight = 0.42f;

// How long the steps of the fast clouds are, as times the best
static constexpr float FastSteps = 3.0f;

// The least size and thickness, so nothing is divided by 0
static constexpr float LeastSize = 0.05f;

bool LVulkanCloudsLibrary::IsDrawn(const FDrawScene& Scene)
{
    return HasClouds(Scene) && LVulkanSkyLibrary::IsDrawn(Scene);
}

void LVulkanCloudsLibrary::WriteConstants(FVulkanScenePass& Pass, FCloudConstants& Constants)
{
    if (!HasClouds(*Pass.Scene))
    {
        return;
    }
    const FSceneView& View = Pass.Scene->View;
    const FRenderSky& Sky = View.Sky.GetValue();
    const FRenderClouds& Clouds = Sky.Clouds.GetValue();
    MVulkanDevice& Device = *Pass.Device;
    ReserveNoise(Device, *Pass.CloudNoise);
    LVulkanSkyLibrary::ReserveTables(Device, *Pass.State);
    Constants.Coverage = LMathLibrary::Min(Clouds.Coverage, 1.0f);
    Constants.Density = Clouds.Density;
    Constants.Size = LMathLibrary::Max(Clouds.Size, LeastSize);
    Constants.Bottom = LMathLibrary::Max(Clouds.Bottom, 0.0f);
    Constants.Thickness = LMathLibrary::Max(Clouds.Thickness, LeastSize);
    Constants.EyeHeight = LVulkanSkyLibrary::GetHeight(Sky);
    Constants.Weather = Pass.CloudNoise->Weather->TextureIndex;
    Constants.Shape = Pass.CloudNoise->Shape->TextureIndex;
    Constants.Detail = Pass.CloudNoise->Detail->TextureIndex;
    Constants.GroundLight = Pass.State->SkyGroundLight->TextureIndex;

    // Numbers stay small, and so exact, however far the wind blew
    const float Weather = WeatherRepeats * Constants.Size;
    Constants.Place = GetPart(Clouds.Place * (1.0f / Weather)) * Weather;
    Constants.Region = GetPart(Clouds.Place * (1.0f / (RegionRepeats * Constants.Size)));
    WriteLight(View, Constants);
    if (Clouds.bCastShadows)
    {
        WriteShadow(Pass, Constants);
    }
    if (IsDrawn(*Pass.Scene))
    {
        FVulkanSceneImages& Images = *Pass.Images;
        if (!Images.Clouds.IsValid())
        {
            const VkExtent2D Half = VkExtent2D((Pass.Size.width + 1) / 2, (Pass.Size.height + 1) / 2);
            Images.MarchedClouds = Device.MakeTarget(Half, MVulkanScenePipelines::LightFormat, "Clouds");
            Images.Clouds = Device.MakeTarget(Half, MVulkanScenePipelines::LightFormat, "Clouds smoothed");
        }
        Constants.Image = Images.Clouds->TextureIndex;
    }
}

void LVulkanCloudsLibrary::RecordShadow(FVulkanScenePass& Pass)
{
    if (!HasClouds(*Pass.Scene))
    {
        return;
    }
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.CloudShadow");
    FVulkanCloudNoise& Noise = *Pass.CloudNoise;
    if (!Noise.bDrawn)
    {
        Noise.bDrawn = true;
        RecordNoise(Pass, *Noise.Weather, 0);
        RecordNoise(Pass, *Noise.Shape, ShapeTexels);
        RecordNoise(Pass, *Noise.Detail, DetailTexels);
    }
    if (!Pass.bCloudShadowChanged)
    {
        return;
    }
    FVulkanImage& Shadow = *Pass.State->CloudShadow;
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(Shadow, EGpuUse::ColorTarget));
    LVulkanSceneDrawsLibrary::DrawOver(Pass, Shadow, EScenePipeline::CloudShadow, GetConstants(Pass), false);
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(Shadow, EGpuUse::ShaderRead));
}

void LVulkanCloudsLibrary::Record(FVulkanScenePass& Pass)
{
    if (!IsDrawn(*Pass.Scene))
    {
        return;
    }
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Clouds");
    FVulkanSceneImages& Images = *Pass.Images;
    FCloudMarchConstants Constants = GetConstants(Pass);
    const FGpuAccess Marched[] = {
        FGpuAccess(*Images.Depth, EGpuUse::ShaderRead), FGpuAccess(*Images.MarchedClouds, EGpuUse::ColorTarget)};
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Marched);
    LVulkanSceneDrawsLibrary::DrawOver(Pass, *Images.MarchedClouds, EScenePipeline::CloudMarch, Constants, false);

    const FGpuAccess Smoothed[] = {
        FGpuAccess(*Images.MarchedClouds, EGpuUse::ShaderRead), FGpuAccess(*Images.Clouds, EGpuUse::ColorTarget)};
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Smoothed);
    Constants.Marched = Images.MarchedClouds->TextureIndex;
    LVulkanSceneDrawsLibrary::DrawOver(Pass, *Images.Clouds, EScenePipeline::CloudSmooth, Constants, false);
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(*Images.Clouds, EGpuUse::ShaderRead));
}

bool LVulkanCloudsLibrary::HasClouds(const FDrawScene& Scene)
{
    if (!LVulkanSkyLibrary::IsLit(Scene) || !Scene.View.Sky.GetValue().Clouds.IsSet())
    {
        return false;
    }
    const FRenderClouds& Clouds = Scene.View.Sky.GetValue().Clouds.GetValue();
    return Clouds.Coverage > 0.0f && Clouds.Density > 0.0f;
}

void LVulkanCloudsLibrary::ReserveNoise(MVulkanDevice& Device, FVulkanCloudNoise& Noise)
{
    if (Noise.Weather.IsValid())
    {
        return;
    }
    static constexpr VkFormat Format = MVulkanScenePipelines::CloudNoiseFormat;
    Noise.Weather = Device.MakeTarget(WeatherSize, Format, "Clouds' weather");
    Noise.Shape = Device.MakeTarget(ShapeSize, Format, "Clouds' shape");
    Noise.Detail = Device.MakeTarget(DetailSize, Format, "Clouds' detail");
}

void LVulkanCloudsLibrary::RecordNoise(FVulkanScenePass& Pass, FVulkanImage& Target, uint32 Size)
{
    FCloudNoiseConstants Constants;
    Constants.Size = Size;
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(Target, EGpuUse::ColorTarget));
    LVulkanSceneDrawsLibrary::DrawOver(Pass, Target, EScenePipeline::CloudNoise, Constants, false);
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(Target, EGpuUse::ShaderRead));
}

void LVulkanCloudsLibrary::WriteLight(const FSceneView& View, FCloudConstants& Constants)
{
    const FRenderSky& Sky = View.Sky.GetValue();
    const FVector Sun = LVulkanSkyLibrary::GetSunDirection(Sky);
    const float Highest = Constants.Bottom + Constants.Thickness;
    const float Edge = -LMathLibrary::Sqrt(Highest * (2.0f * Sky.PlanetRadius + Highest)) / (Sky.PlanetRadius + Highest);
    const bool bMoon = Sky.bMoonlight && Sun.Z < Edge;
    const FLinearColor Light = bMoon ? View.SunLight : Sky.SunLight;
    Constants.Sun = bMoon ? -View.SunDirection.GetSafeNormal() : Sun;
    Constants.SunLight = FVector(Light.R, Light.G, Light.B);
    Constants.Moonlight = bMoon ? 1 : 0;
}

void LVulkanCloudsLibrary::WriteShadow(FVulkanScenePass& Pass, FCloudConstants& Constants)
{
    FVulkanViewState& State = *Pass.State;
    if (!State.CloudShadow.IsValid())
    {
        State.CloudShadow =
            Pass.Device->MakeTarget(ShadowSize, MVulkanScenePipelines::CloudShadowFormat, "Clouds' shadow");
    }
    const FVector Light = -Pass.Scene->View.SunDirection.GetSafeNormal();
    const float Rise = LMathLibrary::Max(Light.Z, LowSun);
    Constants.Shadow = State.CloudShadow->TextureIndex;
    Constants.Lean = FVector2(Light.X / Rise, Light.Y / Rise);
    Constants.MeanLight = 1.0f - (1.0f - CoveredLight) * Constants.Coverage;
    Constants.ShadowShare = LMathLibrary::Clamp((Light.Z - LowSun) / (HighSun - LowSun), 0.0f, 1.0f);

    if (Constants.ShadowShare <= 0.0f)
    {
        return;
    }

    // The middle goes with the eye in steps, so the image stays the same while the eye moves little
    const FVector2 Middle = Constants.Place + Constants.Lean * (Constants.Bottom - Constants.EyeHeight);
    Constants.ShadowMiddle = FVector2(LMathLibrary::Floor(Middle.X / ShadowStep + 0.5f) * ShadowStep,
        LMathLibrary::Floor(Middle.Y / ShadowStep + 0.5f) * ShadowStep);
    FVulkanCloudShadowKey Key;
    Key.Middle = Constants.ShadowMiddle;
    Key.Lean = Constants.Lean;
    Key.Coverage = Constants.Coverage;
    Key.Density = Constants.Density;
    Key.Size = Constants.Size;
    Key.Bottom = Constants.Bottom;
    Key.Thickness = Constants.Thickness;
    Pass.bCloudShadowChanged = !State.CloudShadowKey.IsSet() || !(State.CloudShadowKey.GetValue() == Key);
    State.CloudShadowKey = Key;
}

FVector2 LVulkanCloudsLibrary::GetPart(FVector2 Value)
{
    return FVector2(Value.X - LMathLibrary::Floor(Value.X), Value.Y - LMathLibrary::Floor(Value.Y));
}

FCloudMarchConstants LVulkanCloudsLibrary::GetConstants(const FVulkanScenePass& Pass)
{
    const FSceneView& View = Pass.Scene->View;
    const FRenderSky& Sky = View.Sky.GetValue();
    const FVector2 Size = Pass.GetViewSize();
    FCloudMarchConstants Constants;
    Constants.Scene = Pass.GetSlot().Constants->Address;
    Constants.Height = LVulkanSkyLibrary::GetHeight(Sky);
    Constants.PlanetRadius = Sky.PlanetRadius;
    Constants.Forward = Pass.Forward;
    Constants.Depth = Pass.Images->Depth->TextureIndex;
    Constants.Right = View.GetPictureRight(Size);
    Constants.NearClip = LMathLibrary::Max(View.NearClip, 0.01f);
    Constants.Up = View.GetPictureUp(Size);
    Constants.StepLength = Pass.Scene->Settings.bFastClouds ? FastSteps : 1.0f;
    return Constants;
}
