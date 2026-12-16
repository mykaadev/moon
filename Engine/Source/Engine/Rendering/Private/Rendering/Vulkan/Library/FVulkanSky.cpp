#include "Rendering/Vulkan/Library/FVulkanSky.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

// The sizes of the tables, and the least height of an eye in kilometers
static constexpr VkExtent2D TransmittanceSize{256, 64};
static constexpr VkExtent2D ScatteringSize{32, 32};
static constexpr VkExtent2D GroundLightSize{64, 1};
static constexpr VkExtent2D SkyViewSize{192, 108};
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
        && View.Projection == ECameraProjection::Perspective;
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
    Pass.Frames->BeginZone(Pass.Commands, "GPU.SkyTables");
    ReserveTables(*Pass.Device, State);
    const FVector Sun = GetSunDirection(View);
    FSkyTableConstants Constants{
        .SunDirection = {Sun.X, Sun.Y, Sun.Z},
        .Height = GetHeight(Sky),
        .GroundColor = {Sky.GroundColor.R, Sky.GroundColor.G, Sky.GroundColor.B},
        .PlanetRadius = Sky.PlanetRadius,
        .AirDensity = Sky.AirDensity,
        .Haze = Sky.Haze,
        .Transmittance = State.SkyTransmittance->TextureIndex,
        .Scattering = State.SkyScattering->TextureIndex,
        .GroundLight = 0,
    };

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
    Pass.Frames->EndZone(Pass.Commands);
}

void FVulkanSky::RecordLight(FVulkanScenePass& Pass)
{
    if (!IsLit(*Pass.Scene))
    {
        return;
    }
    const FSceneView& View = Pass.Scene->View;
    const FVector Sun = GetSunDirection(View);
    FVulkanBuffer& Scene = *Pass.GetSlot().Constants;
    Pass.Frames->BeginZone(Pass.Commands, "GPU.SkyLight");
    const FGpuAccess Written[] = {{.Buffer = &Scene, .Use = EGpuUse::ShaderWrite}};
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, Written);
    const FSkyLightConstants Constants{
        .Scene = Scene.Address,
        .Height = GetHeight(View.Sky.GetValue()),
        .PlanetRadius = View.Sky.GetValue().PlanetRadius,
        .SunDirection = {Sun.X, Sun.Y, Sun.Z},
        .Transmittance = Pass.State->SkyTransmittance->TextureIndex,
        .SkyView = Pass.State->SkyView->TextureIndex,
    };
    Pass.Pipelines->Bind(Pass.Commands, EScenePipeline::SkyLight);
    Pass.Pipelines->PushConstants(Pass.Commands, &Constants, sizeof(Constants));
    vkCmdDispatch(Pass.Commands, 1, 1, 1);
    const FGpuAccess Read[] = {{.Buffer = &Scene, .Use = EGpuUse::ShaderRead}};
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, Read);
    Pass.Frames->EndZone(Pass.Commands);
}

void FVulkanSky::Draw(FVulkanScenePass& Pass)
{
    if (!IsDrawn(*Pass.Scene))
    {
        return;
    }
    const FSceneView& View = Pass.Scene->View;
    const FVector2 Shown = View.GetShownSize({static_cast<float>(Pass.Size.width), static_cast<float>(Pass.Size.height)}, 1.0f);
    const FVector Forward = View.Rotation.RotateVector(FVector::Forward());
    const FVector Right = View.Rotation.RotateVector(FVector::Right()) * (Shown.X * 0.5f);
    const FVector Up = View.Rotation.RotateVector(FVector::Up()) * (Shown.Y * 0.5f);
    const FVector Sun = GetSunDirection(View);
    const FSkyConstants Constants{
        .Exposure = Pass.State->Exposure->Address,
        .Height = GetHeight(View.Sky.GetValue()),
        .PlanetRadius = View.Sky.GetValue().PlanetRadius,
        .Forward = {Forward.X, Forward.Y, Forward.Z},
        .Transmittance = Pass.State->SkyTransmittance->TextureIndex,
        .Right = {Right.X, Right.Y, Right.Z},
        .SkyView = Pass.State->SkyView->TextureIndex,
        .Up = {Up.X, Up.Y, Up.Z},
        .Unused0 = 0,
        .SunDirection = {Sun.X, Sun.Y, Sun.Z},
        .ShowGround = View.Sky.GetValue().bShowGround ? 1u : 0u,
        .SunLight = {View.SunLight.R, View.SunLight.G, View.SunLight.B},
    };
    Pass.Frames->BeginZone(Pass.Commands, "GPU.Sky");
    Pass.Pipelines->Bind(Pass.Commands, EScenePipeline::Sky);
    Pass.Pipelines->PushConstants(Pass.Commands, &Constants, sizeof(Constants));
    vkCmdDraw(Pass.Commands, 3, 1, 0, 0);
    Pass.Frames->CountDraws(1);
    Pass.Frames->EndZone(Pass.Commands);
}

void FVulkanSky::ReserveTables(MVulkanDevice& Device, FVulkanViewState& State)
{
    if (State.SkyView.IsValid())
    {
        return;
    }
    const auto Make = [&Device](VkExtent2D Size, FStringView Label)
    {
        TResult<TUniquePtr<FVulkanImage>> Image = Device.CreateImage(Size.width, Size.height,
            MVulkanScenePipelines::LightFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, Label);
        ENGINE_CHECKF(Image.IsOk(), "{}", Image.GetError().Message);
        TUniquePtr<FVulkanImage> Made = Image.StealValue();
        Device.AddTexture(*Made);
        return Made;
    };
    State.SkyTransmittance = Make(TransmittanceSize, "Sky transmittance");
    State.SkyScattering = Make(ScatteringSize, "Sky scattering");
    State.SkyGroundLight = Make(GroundLightSize, "Sky light on the ground");
    State.SkyView = Make(SkyViewSize, "Sky view");
}

void FVulkanSky::RecordTable(
    FVulkanScenePass& Pass, FVulkanImage& Target, EScenePipeline Pipeline, const FSkyTableConstants& Constants)
{
    const FGpuAccess Drawn[] = {{.Image = &Target, .Use = EGpuUse::ColorTarget}};
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, Drawn);
    FVulkanSceneDraws::DrawOver(Pass, Target, Pipeline, &Constants, sizeof(Constants), false);
    const FGpuAccess Read[] = {{.Image = &Target, .Use = EGpuUse::ShaderRead}};
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, Read);
}

FVector FVulkanSky::GetSunDirection(const FSceneView& View)
{
    return View.SunDirection.GetSafeNormal() * -1.0f;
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
