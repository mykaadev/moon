#include "Views/Library/FEditorViews.h"

#include "Components/Data/Components.h"
#include "Rendering/Library/FRenderFrames.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderViews.h"
#include "Views/MEditorViewCamera.h"
#include "World/MWorld.h"

// The light a scene with no lights of its own gets: a sun at noon from the side, and a clear sky
static constexpr FVector DefaultSunDirection = FVector(-0.45f, -0.3f, -0.84f);
static constexpr float DefaultSunLux = 100000.0f;
static constexpr float DefaultSkyNits = 5000.0f;

FRenderFrame FEditorViews::MakeFrame(MWorld& World, const MEditorViewCamera& View, FVector2 PictureSize, const FRenderViewDesc& Mode)
{
    FRenderFrame Frame;
    Frame.bScene = true;
    FSceneView& Scene = Frame.Scene;
    Scene.Eye = View.GetPose().GetEye();
    Scene.Rotation = View.GetPose().GetRotation();
    Scene.Projection = View.GetPose().IsOrthographic() ? ECameraProjection::Orthographic : ECameraProjection::Perspective;
    Scene.FieldOfView = View.GetFieldOfView();
    Scene.ViewSize = FMath::Max(FMath::Min(PictureSize.X, PictureSize.Y), 1.0f) / FMath::Max(View.GetPose().PixelsPerCentimeter, 1.0e-6f);
    Scene.NearClip = 2.0f;
    FRenderViews::SetMode(Mode, Scene);

    // A view that draws no light, such as Unlit, needs no point or spot light
    Frame.bLocalLights = FRenderViews::HasSceneLight(Mode.Output);

    // The exposure of the scene's camera, the active one with the highest priority, else automatic
    const FCameraComponent* SceneCamera = nullptr;
    const auto ConsiderCamera = [&SceneCamera](MEntity, const FCameraComponent& Camera)
    {
        if (Camera.bActive && (SceneCamera == nullptr || Camera.Priority > SceneCamera->Priority))
        {
            SceneCamera = &Camera;
        }
    };
    World.Each<FCameraComponent>(ConsiderCamera);
    if (SceneCamera != nullptr)
    {
        Scene.Exposure = SceneCamera->Exposure;
        Scene.BloomIntensity = SceneCamera->BloomIntensity;
    }
    else
    {
        FExposureSettings Automatic;
        Automatic.bAutomatic = true;
        Automatic.AdaptationSpeed = 3.0f;
        Scene.Exposure = Automatic;
    }

    // The scene's lights, or a sun and a sky, so a new scene is never black
    const FRenderFrames::FFoundLights Found = FRenderFrames::AddLights(World, Scene);
    if (!Found.bAny)
    {
        SetDefaultLight(Scene);
    }
    Frame.bSeveralSuns = Found.SunCount > 1;
    Frame.bSeveralSkies = Found.SkyCount > 1;
    return Frame;
}

void FEditorViews::SetDefaultLight(FSceneView& Scene)
{
    Scene.Sky.Reset();
    Scene.bSunShadows = false;
    Scene.Shadows = {};
    Scene.SunDirection = DefaultSunDirection.GetSafeNormal();
    Scene.SunLight = FLinearColor::FromColor(FColor::FromHex(0xFFF2DF)) * DefaultSunLux;
    Scene.SkyLight = FLinearColor::FromColor(FColor::FromHex(0xBBD4FF)) * DefaultSkyNits;
    Scene.GroundAlbedo = FLinearColor::FromColor(FSkyLightComponent().GroundColor);
}
