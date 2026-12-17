#include "Rendering/Vulkan/Library/FVulkanNight.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Library/FStarCatalog.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/Library/FVulkanSky.h"
#include "Rendering/Vulkan/MGpuZone.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

// The size of the picture of the Milky Way
static constexpr VkExtent2D MilkyWaySize = VkExtent2D(2048, 1024);

// Half the width of the real moon in the sky, in radians
static constexpr float RealMoonRadius = 0.00452f;

// Half the width of a star's square, in pixels, on a picture up to StarHeight pixels high; it grows with a higher one
static constexpr float StarRadius = 2.0f;
static constexpr float StarHeight = 1080.0f;

void FVulkanNight::WriteConstants(FVulkanScenePass& Pass, FSceneConstants& Constants)
{
    const FSceneView& View = Pass.Scene->View;
    if (!View.Sky.IsSet())
    {
        return;
    }
    const FRenderSky& Sky = View.Sky.GetValue();
    Constants.SkySunDirection = FVulkanSky::GetSunDirection(Sky);
    Constants.SkySunLight = FVector(Sky.SunLight.R, Sky.SunLight.G, Sky.SunLight.B);
    if (HasStars(Pass))
    {
        const FRenderStars& Stars = Sky.Stars.GetValue();
        const FStarCatalog::FAxes Galaxy = FStarCatalog::GetGalaxy();
        ReserveNightSky(*Pass.Device, *Pass.NightSky);
        Constants.StarBrightness = Stars.Brightness;
        Constants.MilkyWayBrightness = Stars.MilkyWay;
        Constants.GalaxyX = Stars.Rotation.RotateVector(Galaxy.X);
        Constants.GalaxyY = Stars.Rotation.RotateVector(Galaxy.Y);
        Constants.GalaxyZ = Stars.Rotation.RotateVector(Galaxy.Z);
        Constants.MilkyWay = Pass.NightSky->MilkyWay->TextureIndex;
    }
    if (Sky.Moon.IsSet())
    {
        // Its light comes from a disk of the real size, so a larger one gives no more
        const FRenderMoon& Moon = Sky.Moon.GetValue();
        const FLinearColor Light = Moon.Light * (1.0f / (FMath::Pi * RealMoonRadius * RealMoonRadius));
        Constants.MoonDirection = -Moon.Rotation.RotateVector(FVector::Forward());
        Constants.MoonRadius = RealMoonRadius * Moon.Size;
        Constants.MoonRight = -Moon.Rotation.RotateVector(FVector::Right());
        Constants.MoonUp = Moon.Rotation.RotateVector(FVector::Up());
        Constants.MoonLight = FVector(Light.R, Light.G, Light.B);
    }
}

void FVulkanNight::RecordMilkyWay(FVulkanScenePass& Pass)
{
    if (!HasStars(Pass) || Pass.NightSky->bDrawn)
    {
        return;
    }
    Pass.NightSky->bDrawn = true;
    FVulkanImage& Picture = *Pass.NightSky->MilkyWay;
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, FGpuAccess(Picture, EGpuUse::ColorTarget));
    FVulkanSceneDraws::DrawOver(Pass, Picture, EScenePipeline::MilkyWay, false);
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, FGpuAccess(Picture, EGpuUse::ShaderRead));
}

void FVulkanNight::DrawStars(FVulkanScenePass& Pass)
{
    if (!HasStars(Pass) || Pass.Scene->View.Sky.GetValue().Stars.GetValue().Brightness <= 0.0f)
    {
        return;
    }
    const FRenderSky& Sky = Pass.Scene->View.Sky.GetValue();
    const FVector2 Size = Pass.GetViewSize();
    FStarConstants Constants;
    Constants.Scene = Pass.GetSlot().Constants->Address;
    Constants.Exposure = Pass.State->Exposure->Address;
    Constants.Stars = Pass.NightSky->Stars->Address;
    Constants.Pixel = FVector2(2.0f / Size.X, 2.0f / Size.Y);
    Constants.Radius = StarRadius * FMath::Max(Size.Y / StarHeight, 1.0f);
    Constants.ShowGround = Sky.bShowGround ? 1u : 0u;
    Constants.Height = FVulkanSky::GetHeight(Sky);
    Constants.PlanetRadius = Sky.PlanetRadius;
    Constants.Transmittance = Pass.State->SkyTransmittance->TextureIndex;
    Constants.SkyView = Pass.State->SkyView->TextureIndex;
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Stars");
    FVulkanSceneDraws::Draw(Pass, EScenePipeline::Stars, Constants, Pass.NightSky->StarCorners);
}

bool FVulkanNight::HasStars(const FVulkanScenePass& Pass)
{
    return FVulkanSky::IsDrawn(*Pass.Scene) && Pass.Scene->View.Sky.GetValue().Stars.IsSet();
}

void FVulkanNight::ReserveNightSky(MVulkanDevice& Device, FVulkanNightSky& NightSky)
{
    if (NightSky.Stars.IsValid())
    {
        return;
    }
    const TArray<FStarCatalog::FStar> Stars = FStarCatalog::MakeStars();
    const TArrayView<const uint8> Bytes(
        reinterpret_cast<const uint8*>(Stars.GetData()), Stars.Num() * static_cast<int32>(sizeof(FStarCatalog::FStar)));
    TResult<TUniquePtr<FVulkanBuffer>> Buffer =
        Device.CreateBuffer(static_cast<VkDeviceSize>(Bytes.Num()), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Stars");
    ENGINE_CHECKF(Buffer.IsOk(), "{}", Buffer.GetError().Message);
    NightSky.Stars = Buffer.StealValue();
    NightSky.StarCorners = static_cast<uint32>(Stars.Num()) * 6;
    const TResult<void> Uploaded = Device.Upload(*NightSky.Stars, Bytes);
    ENGINE_CHECKF(Uploaded.IsOk(), "{}", Uploaded.GetError().Message);
    NightSky.MilkyWay = Device.MakeTarget(MilkyWaySize, MVulkanScenePipelines::LightFormat, "Milky Way");
}
