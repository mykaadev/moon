#include "Rendering/Vulkan/Libraries/LVulkanSkyLibrary.h"

#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

// The sizes of the tables, and the least height of an eye in kilometers
static constexpr VkExtent2D TransmittanceSize = VkExtent2D(256, 64);
static constexpr VkExtent2D ScatteringSize = VkExtent2D(32, 32);
static constexpr VkExtent2D GroundLightSize = VkExtent2D(64, 1);
static constexpr VkExtent2D SkyViewSize = VkExtent2D(192, 108);
static constexpr float LeastHeight = 0.005f;

bool LVulkanSkyLibrary::IsLit(const FDrawScene& Scene)
{
    return Scene.View.Sky.IsSet() && LRenderViewsLibrary::HasSceneLight(Scene.View.ViewMode);
}

bool LVulkanSkyLibrary::IsDrawn(const FDrawScene& Scene)
{
    return Scene.View.Sky.IsSet() && ShowsAir(Scene);
}

bool LVulkanSkyLibrary::ShowsAir(const FDrawScene& Scene)
{
    const FSceneView& View = Scene.View;
    return LRenderViewsLibrary::HasSceneLight(View.ViewMode) && View.ViewMode != ESceneViewMode::Lighting
        && View.IsPerspective();
}

void LVulkanSkyLibrary::RecordTables(FVulkanScenePass& Pass)
{
    if (!IsLit(*Pass.Scene))
    {
        return;
    }
    FVulkanViewState& State = *Pass.State;
    const FSceneView& View = Pass.Scene->View;
    const FRenderSky& Sky = View.Sky.GetValue();
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.SkyTables");
    ReserveTables(*Pass.Device, State);
    const FVector Sun = GetSunDirection(Sky);
    FSkyTableConstants Constants;
    Constants.SunDirection = Sun;
    Constants.Height = GetHeight(Sky);
    Constants.GroundColor = FVector(Sky.GroundColor.R, Sky.GroundColor.G, Sky.GroundColor.B);
    Constants.PlanetRadius = Sky.PlanetRadius;
    Constants.AirDensity = Sky.AirDensity;
    Constants.Haze = Sky.Haze;
    Constants.Transmittance = State.SkyTransmittance->TextureIndex;
    Constants.Scattering = State.SkyScattering->TextureIndex;
    Constants.GroundLight = 0;

    // Each table reads the ones before it
    if (!State.SkyAir.IsSet() || !HasSameAir(State.SkyAir.GetValue(), Sky))
    {
        State.SkyAir = Sky;
        RecordTable(Pass, *State.SkyTransmittance, EScenePipeline::SkyTransmittance, Constants);
        RecordTable(Pass, *State.SkyScattering, EScenePipeline::SkyScattering, Constants);
        RecordTable(Pass, *State.SkyGroundLight, EScenePipeline::SkyGroundLight, Constants);
    }
    Constants.GroundLight = State.SkyGroundLight->TextureIndex;
    RecordTable(Pass, *State.SkyView, EScenePipeline::SkyView, Constants);
}

void LVulkanSkyLibrary::RecordLight(FVulkanScenePass& Pass)
{
    if (!IsLit(*Pass.Scene))
    {
        return;
    }
    const FSceneView& View = Pass.Scene->View;
    const FRenderSky& Sky = View.Sky.GetValue();
    FVulkanBuffer& Scene = *Pass.GetSlot().Constants;
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.SkyLight");
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(Scene, EGpuUse::ShaderWrite));
    FSkyLightConstants Constants;
    Constants.Scene = Scene.Address;
    Constants.Height = GetHeight(Sky);
    Constants.PlanetRadius = Sky.PlanetRadius;
    Constants.GroundColor = FVector(Sky.GroundColor.R, Sky.GroundColor.G, Sky.GroundColor.B);
    Constants.LightCosine = -View.SunDirection.GetSafeNormal().Z;
    Constants.Moonlight = Sky.bMoonlight ? 1u : 0u;
    Constants.Transmittance = Pass.State->SkyTransmittance->TextureIndex;
    Constants.SkyView = Pass.State->SkyView->TextureIndex;
    Constants.GroundLight = Pass.State->SkyGroundLight->TextureIndex;
    LVulkanSceneDrawsLibrary::Dispatch(Pass, EScenePipeline::SkyLight, Constants);
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(Scene, EGpuUse::ShaderRead));
}

void LVulkanSkyLibrary::Draw(FVulkanScenePass& Pass)
{
    if (!IsDrawn(*Pass.Scene))
    {
        return;
    }
    const FSceneView& View = Pass.Scene->View;
    const FVector2 Size = Pass.GetViewSize();
    FSkyConstants Constants;
    Constants.Scene = Pass.GetSlot().Constants->Address;
    Constants.Exposure = Pass.State->Exposure->Address;
    Constants.Height = GetHeight(View.Sky.GetValue());
    Constants.PlanetRadius = View.Sky.GetValue().PlanetRadius;
    Constants.ShowGround = View.Sky.GetValue().bShowGround ? 1u : 0u;
    Constants.Forward = Pass.Forward;
    Constants.Transmittance = Pass.State->SkyTransmittance->TextureIndex;
    Constants.Right = View.GetPictureRight(Size);
    Constants.SkyView = Pass.State->SkyView->TextureIndex;
    Constants.Up = View.GetPictureUp(Size);
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Sky");
    LVulkanSceneDrawsLibrary::Draw(Pass, EScenePipeline::Sky, Constants);
}

void LVulkanSkyLibrary::ReserveTables(MVulkanDevice& Device, FVulkanViewState& State)
{
    if (State.SkyView.IsValid())
    {
        return;
    }
    static constexpr VkFormat Format = MVulkanScenePipelines::LightFormat;
    State.SkyTransmittance = Device.MakeTarget(TransmittanceSize, Format, "Sky transmittance");
    State.SkyScattering = Device.MakeTarget(ScatteringSize, Format, "Sky scattering");
    State.SkyGroundLight = Device.MakeTarget(GroundLightSize, Format, "Sky light on the ground");
    State.SkyView = Device.MakeTarget(SkyViewSize, Format, "Sky view");
}

void LVulkanSkyLibrary::RecordTable(
    FVulkanScenePass& Pass, FVulkanImage& Target, EScenePipeline Pipeline, const FSkyTableConstants& Constants)
{
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(Target, EGpuUse::ColorTarget));
    LVulkanSceneDrawsLibrary::DrawOver(Pass, Target, Pipeline, Constants, false);
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, FGpuAccess(Target, EGpuUse::ShaderRead));
}

FVector LVulkanSkyLibrary::GetSunDirection(const FRenderSky& Sky)
{
    return Sky.SunDirection.GetSafeNormal() * -1.0f;
}

float LVulkanSkyLibrary::GetHeight(const FRenderSky& Sky)
{
    return LMathLibrary::Max(Sky.Height, LeastHeight);
}

bool LVulkanSkyLibrary::HasSameAir(const FRenderSky& Left, const FRenderSky& Right)
{
    return Left.PlanetRadius == Right.PlanetRadius && Left.AirDensity == Right.AirDensity && Left.Haze == Right.Haze
        && Left.GroundColor.R == Right.GroundColor.R && Left.GroundColor.G == Right.GroundColor.G
        && Left.GroundColor.B == Right.GroundColor.B;
}
