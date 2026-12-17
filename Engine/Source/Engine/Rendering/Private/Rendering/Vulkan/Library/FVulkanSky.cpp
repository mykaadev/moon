#include "Rendering/Vulkan/Library/FVulkanSky.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/MGpuZone.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

// The sizes of the tables, and the least height of an eye in kilometers
static constexpr VkExtent2D TransmittanceSize = VkExtent2D(256, 64);
static constexpr VkExtent2D ScatteringSize = VkExtent2D(32, 32);
static constexpr VkExtent2D GroundLightSize = VkExtent2D(64, 1);
static constexpr VkExtent2D SkyViewSize = VkExtent2D(192, 108);
static constexpr float LeastHeight = 0.005f;

bool FVulkanSky::IsLit(const FDrawScene& Scene)
{
    return Scene.View.Sky.IsSet() && FRenderViews::HasSceneLight(Scene.View.ViewMode);
}

bool FVulkanSky::IsDrawn(const FDrawScene& Scene)
{
    return Scene.View.Sky.IsSet() && ShowsAir(Scene);
}

bool FVulkanSky::ShowsAir(const FDrawScene& Scene)
{
    const FSceneView& View = Scene.View;
    return FRenderViews::HasSceneLight(View.ViewMode) && View.ViewMode != ESceneViewMode::Lighting
        && View.IsPerspective();
}

void FVulkanSky::RecordTables(FVulkanScenePass& Pass)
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

void FVulkanSky::RecordLight(FVulkanScenePass& Pass)
{
    if (!IsLit(*Pass.Scene))
    {
        return;
    }
    const FSceneView& View = Pass.Scene->View;
    const FRenderSky& Sky = View.Sky.GetValue();
    FVulkanBuffer& Scene = *Pass.GetSlot().Constants;
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.SkyLight");
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, FGpuAccess(Scene, EGpuUse::ShaderWrite));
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
    FVulkanSceneDraws::Dispatch(Pass, EScenePipeline::SkyLight, Constants);
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, FGpuAccess(Scene, EGpuUse::ShaderRead));
}

void FVulkanSky::Draw(FVulkanScenePass& Pass)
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
    Constants.Forward = View.GetForward();
    Constants.Transmittance = Pass.State->SkyTransmittance->TextureIndex;
    Constants.Right = View.GetPictureRight(Size);
    Constants.SkyView = Pass.State->SkyView->TextureIndex;
    Constants.Up = View.GetPictureUp(Size);
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Sky");
    FVulkanSceneDraws::Draw(Pass, EScenePipeline::Sky, Constants);
}

void FVulkanSky::ReserveTables(MVulkanDevice& Device, FVulkanViewState& State)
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

void FVulkanSky::RecordTable(
    FVulkanScenePass& Pass, FVulkanImage& Target, EScenePipeline Pipeline, const FSkyTableConstants& Constants)
{
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, FGpuAccess(Target, EGpuUse::ColorTarget));
    FVulkanSceneDraws::DrawOver(Pass, Target, Pipeline, Constants, false);
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, FGpuAccess(Target, EGpuUse::ShaderRead));
}

FVector FVulkanSky::GetSunDirection(const FRenderSky& Sky)
{
    return Sky.SunDirection.GetSafeNormal() * -1.0f;
}

float FVulkanSky::GetHeight(const FRenderSky& Sky)
{
    return FMath::Max(Sky.Height, LeastHeight);
}

bool FVulkanSky::HasSameAir(const FRenderSky& Left, const FRenderSky& Right)
{
    return Left.PlanetRadius == Right.PlanetRadius && Left.AirDensity == Right.AirDensity && Left.Haze == Right.Haze
        && Left.GroundColor.R == Right.GroundColor.R && Left.GroundColor.G == Right.GroundColor.G
        && Left.GroundColor.B == Right.GroundColor.B;
}
