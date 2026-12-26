#include "Rendering/Vulkan/Libraries/LVulkanNightLibrary.h"

#include "Rendering/Libraries/LStarCatalogLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSkyLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

// The size of the picture of the Milky Way
static constexpr VkExtent2D MilkyWaySize = VkExtent2D(2048, 1024);

// Half the width of the real moon in the sky, in radians
static constexpr float RealMoonRadius = 0.00452f;

// Half the width of a star's square in pixels, up to StarHeight pixels high
static constexpr float StarRadius = 2.0f;
static constexpr float StarHeight = 1080.0f;

void LVulkanNightLibrary::WriteConstants(FVulkanScenePass& Pass, FSceneConstants& Constants)
{
    const FSceneView& View = Pass.Scene->View;
    if (!View.Sky.IsSet())
    {
        return;
    }
    const FRenderSky& Sky = View.Sky.GetValue();
    Constants.SkySunDirection = LVulkanSkyLibrary::GetSunDirection(Sky);
    Constants.SkySunLight = FVector(Sky.SunLight.R, Sky.SunLight.G, Sky.SunLight.B);
    if (HasStars(Pass))
    {
        const FRenderStars& Stars = Sky.Stars.GetValue();
        const LStarCatalogLibrary::FAxes Galaxy = LStarCatalogLibrary::GetGalaxy();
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
        const FLinearColor Light = Moon.Light * (1.0f / (LMathLibrary::Pi * RealMoonRadius * RealMoonRadius));
        Constants.MoonDirection = -Moon.Rotation.RotateVector(FVector::Forward());
        Constants.MoonRadius = RealMoonRadius * Moon.Size;
        Constants.MoonRight = -Moon.Rotation.RotateVector(FVector::Right());
        Constants.MoonUp = Moon.Rotation.RotateVector(FVector::Up());
        Constants.MoonLight = FVector(Light.R, Light.G, Light.B);
    }
}

void LVulkanNightLibrary::RecordMilkyWay(FVulkanScenePass& Pass)
{
    if (!HasStars(Pass) || Pass.NightSky->bDrawn)
    {
        return;
    }
    Pass.NightSky->bDrawn = true;
    FVulkanImage& Picture = *Pass.NightSky->MilkyWay;
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(Picture, EGpuUse::ColorTarget));
    LVulkanSceneDrawsLibrary::DrawOver(Pass, Picture, EScenePipeline::MilkyWay, false);
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(Picture, EGpuUse::ShaderRead));
}

void LVulkanNightLibrary::DrawStars(FVulkanScenePass& Pass)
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
    Constants.Radius = StarRadius * LMathLibrary::Max(Size.Y / StarHeight, 1.0f);
    Constants.ShowGround = Sky.bShowGround ? 1u : 0u;
    Constants.Height = LVulkanSkyLibrary::GetHeight(Sky);
    Constants.PlanetRadius = Sky.PlanetRadius;
    Constants.Transmittance = Pass.State->SkyTransmittance->TextureIndex;
    Constants.SkyView = Pass.State->SkyView->TextureIndex;
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Stars");
    LVulkanSceneDrawsLibrary::Draw(Pass, EScenePipeline::Stars, Constants, Pass.NightSky->StarCorners);
}

bool LVulkanNightLibrary::HasStars(const FVulkanScenePass& Pass)
{
    return LVulkanSkyLibrary::IsDrawn(*Pass.Scene) && Pass.Scene->View.Sky.GetValue().Stars.IsSet();
}

void LVulkanNightLibrary::ReserveNightSky(MVulkanDevice& Device, FVulkanNightSky& NightSky)
{
    if (NightSky.Stars.IsValid())
    {
        return;
    }
    const TArray<LStarCatalogLibrary::FStar> Stars = LStarCatalogLibrary::MakeStars();
    const TArrayView<const uint8> Bytes(
        reinterpret_cast<const uint8*>(Stars.GetData()), Stars.Num() * static_cast<int32>(sizeof(LStarCatalogLibrary::FStar)));
    TResult<TUniquePtr<FVulkanBuffer>> Buffer =
        Device.CreateBuffer(static_cast<VkDeviceSize>(Bytes.Num()), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Stars");
    ENGINE_CHECKF(Buffer.IsOk(), "{}", Buffer.GetError().Message);
    NightSky.Stars = Buffer.StealValue();
    NightSky.StarCorners = static_cast<uint32>(Stars.Num()) * 6;
    const TResult<void> Uploaded = Device.Upload(*NightSky.Stars, Bytes);
    ENGINE_CHECKF(Uploaded.IsOk(), "{}", Uploaded.GetError().Message);
    NightSky.MilkyWay = Device.MakeTarget(MilkyWaySize, MVulkanScenePipelines::LightFormat, "Milky Way");
}
