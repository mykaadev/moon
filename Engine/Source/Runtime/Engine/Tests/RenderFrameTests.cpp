#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "FileSystem/Library/FFileSystem.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MShaderReloader.h"
#include "World/Library/FRenderFrames.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

#include <cmath>

// Builds the worlds the render frame tests look at
class FRenderFrameTestLibrary final
{
public: // Functions
    FRenderFrameTestLibrary() = delete;

    /** Adds a camera with Projection to World, at the origin */
    static void AddCamera(MWorld& World, ECameraProjection Projection)
    {
        const MEntity Camera = World.CreateEntity("Camera");
        Camera.Add<FTransformComponent>();
        Camera.Add<FCameraComponent>({.Projection = Projection});
    }

    /** Adds an active sun of Illuminance lux to World */
    static void AddSun(MWorld& World, float Illuminance)
    {
        const MEntity Sun = World.CreateEntity("Sun");
        Sun.Add<FTransformComponent>();
        Sun.Add<FDirectionalLightComponent>({.Illuminance = Illuminance});
    }
};

TEST_CASE("A camera with perspective shows a 3D scene before any mesh is placed")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Perspective);
    World->RefreshTransforms();
    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr);
    CHECK(Frame.Meshes.IsEmpty());
    CHECK(Frame.bScene);
}

TEST_CASE("A flat 2D frame with no meshes and no lights draws no 3D scene")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Orthographic);
    World->RefreshTransforms();
    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr);
    CHECK_FALSE(Frame.bScene);
    CHECK_FALSE(Frame.bSeveralSuns);
}

TEST_CASE("A flat 2D frame draws a 3D scene for a gameplay 3D line or point, with its size and on-top choice")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Orthographic);
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    Debug.SetShown("ai.paths", true);
    World->RefreshTransforms();
    CHECK_FALSE(FRenderFrames::Build(*World, 1.0f, &Debug).bScene);

    Debug.Point3D("ai.paths", {0.0f, 0.0f, 100.0f}, 0.0f, 9.0f, true);
    const FRenderFrame WithPoint = FRenderFrames::Build(*World, 1.0f, &Debug);
    CHECK(WithPoint.bScene);
    REQUIRE(WithPoint.DebugShapes.Num() == 1);
    CHECK(WithPoint.DebugShapes[0].Kind == EDebugShape::Point3D);
    CHECK(WithPoint.DebugShapes[0].Thickness == doctest::Approx(9.0f));
    CHECK(WithPoint.DebugShapes[0].bOnTop);

    // The next step forgets the point; a line alone starts the scene too, tested against depth by default
    World->FixedUpdate(1.0f / 60.0f);
    Debug.Line3D("ai.paths", FVector::Zero(), {100.0f, 0.0f, 0.0f});
    const FRenderFrame WithLine = FRenderFrames::Build(*World, 1.0f, &Debug);
    CHECK(WithLine.bScene);
    REQUIRE(WithLine.DebugShapes.Num() == 1);
    CHECK(WithLine.DebugShapes[0].Kind == EDebugShape::Line3D);
    CHECK_FALSE(WithLine.DebugShapes[0].bOnTop);
}

TEST_CASE("Two shining directional lights are reported as several suns; one is not")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Perspective);
    FRenderFrameTestLibrary::AddSun(*World, 100000.0f);
    World->RefreshTransforms();
    CHECK_FALSE(FRenderFrames::Build(*World, 1.0f, nullptr).bSeveralSuns);

    FRenderFrameTestLibrary::AddSun(*World, 0.3f);
    World->RefreshTransforms();
    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr);
    CHECK(Frame.bSeveralSuns);
    CHECK(Frame.Scene.SunLight.R == doctest::Approx(100000.0f));
}

TEST_CASE("A frame takes the camera's exposure and the sun's shadow settings whole, as scene files write them")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Camera = World->CreateEntity("Camera");
    Camera.Add<FTransformComponent>();
    FCameraComponent Lens{.Projection = ECameraProjection::Perspective};
    REQUIRE(FPropertyText::Read(FReflection::GetStruct<FCameraComponent>(), &Lens, "Exposure.bAutomatic = false\nExposure.ExposureValue = 7.0\nExposure.Tonemapper = \"PbrNeutral\"\n").IsOk());
    Camera.Add<FCameraComponent>(Lens);
    const MEntity Sun = World->CreateEntity("Sun");
    Sun.Add<FTransformComponent>();
    FDirectionalLightComponent Light;
    REQUIRE(FPropertyText::Read(FReflection::GetStruct<FDirectionalLightComponent>(), &Light, "Shadows.Distance = 150000.0\nShadows.CascadeCount = 2\n").IsOk());
    Sun.Add<FDirectionalLightComponent>(Light);
    World->RefreshTransforms();

    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr);
    CHECK_FALSE(Frame.Scene.Exposure.bAutomatic);
    CHECK(Frame.Scene.Exposure.ExposureValue == doctest::Approx(7.0f));
    CHECK(Frame.Scene.Exposure.Tonemapper == ETonemapper::PbrNeutral);
    CHECK(Frame.Scene.Shadows.Distance == doctest::Approx(150000.0f));
    CHECK(Frame.Scene.Shadows.CascadeCount == 2);
    CHECK(Frame.Scene.Shadows.DepthBias == doctest::Approx(FShadowSettings{}.DepthBias));
}

TEST_CASE("Complexity adds one step of its ramp per layer, each channel stopping at full, on black, with a legend of layer counts")
{
    REQUIRE(FRenderViews::FindMode("Complexity") == ESceneViewMode::Complexity);
    CHECK(FRenderViews::FindMode("no such view") == ESceneViewMode::Lit);
    const TArrayView<const FColor> Ramp = FRenderViews::GetRamp(ESceneViewMode::Complexity);
    REQUIRE(Ramp.Num() == 1);
    CHECK(FRenderViews::GetRamp(ESceneViewMode::Lit).Num() == 0);

    // One layer is the step itself, two are twice it, and enough layers are white
    const FColor Step = Ramp[0];
    CHECK(FRenderViews::GetComplexityColor(0) == FColor::Black());
    CHECK(FRenderViews::GetComplexityColor(1) == Step);
    CHECK(FRenderViews::GetComplexityColor(2) == FColor{static_cast<uint8>(Step.R * 2), static_cast<uint8>(Step.G * 2), static_cast<uint8>(Step.B * 2), 255});
    CHECK(FRenderViews::GetComplexityColor(64) == FColor::White());
    CHECK(FRenderViews::FindMode("") == ESceneViewMode::Lit);
    CHECK(FRenderViews::GetBackground(ESceneViewMode::Complexity, FColor::Red()) == FColor::Black());
    CHECK(FRenderViews::GetBackground(ESceneViewMode::Lit, FColor::Red()) == FColor::Red());

    TUniquePtr<MWorld> World = MWorld::Create();
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    FRenderViews::AddViews(Debug);
    const FDebugCategory* const Category = Debug.FindCategory("complexity");
    REQUIRE(Category != nullptr);
    CHECK(Category->bMode);
    REQUIRE(Category->Legend.Num() == 7);
    CHECK(Category->Legend[0].Color == Step);
    CHECK(Category->Legend[6].Label == "64+");
}

TEST_CASE("The mip level, shadow cascade and shadow region views have one ramp color per value, named in their legends")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    FRenderViews::AddViews(Debug);

    // Eight mip levels, the last standing for every smaller one, then the color of surfaces with no texture
    REQUIRE(FRenderViews::FindMode("mips") == ESceneViewMode::MipLevels);
    const TArrayView<const FColor> Mips = FRenderViews::GetRamp(ESceneViewMode::MipLevels);
    REQUIRE(Mips.Num() == 8);
    for (int32 Level = 1; Level < Mips.Num(); ++Level)
    {
        CHECK(Mips[Level] != Mips[Level - 1]);
    }
    const FDebugCategory* const MipCategory = Debug.FindCategory("mips");
    REQUIRE(MipCategory != nullptr);
    REQUIRE(MipCategory->Legend.Num() == 9);
    CHECK(MipCategory->Legend[0].Color == Mips[0]);
    CHECK(MipCategory->Legend[0].Label == "0");
    CHECK(MipCategory->Legend[7].Label == "7+");
    CHECK(MipCategory->Legend[8].Label == "None");

    // One color per cascade, and four for where a pixel lies in the kept cascade
    REQUIRE(FRenderViews::FindMode("cascades") == ESceneViewMode::ShadowCascades);
    CHECK(FRenderViews::GetRamp(ESceneViewMode::ShadowCascades).Num() == 4);
    REQUIRE(FRenderViews::FindMode("shadow.regions") == ESceneViewMode::ShadowRegions);
    CHECK(FRenderViews::GetRamp(ESceneViewMode::ShadowRegions).Num() == 4);
    const FDebugCategory* const Regions = Debug.FindCategory("shadow.regions");
    REQUIRE(Regions != nullptr);
    CHECK(Regions->bMode);
    REQUIRE(Regions->Legend.Num() == 4);
    CHECK(Regions->Legend[3].Label == "Redrawn");
}

TEST_CASE("The Draws and Instances views give each value a lasting color of its own, never dark")
{
    CHECK(FRenderViews::FindMode("draws") == ESceneViewMode::Draws);
    CHECK(FRenderViews::FindMode("instances") == ESceneViewMode::Instances);
    CHECK(FRenderViews::GetHashColor(7) == FRenderViews::GetHashColor(7));

    // Known outputs of the hash, which the shaders compute the same way
    CHECK(FRenderViews::GetHashColor(0) == FColor{220, 86, 138, 255});
    CHECK(FRenderViews::GetHashColor(1) == FColor{79, 74, 174, 255});
    CHECK(FRenderViews::GetHashColor(41) == FColor{146, 188, 194, 255});
    for (uint32 Value = 0; Value < 64; ++Value)
    {
        const FColor Color = FRenderViews::GetHashColor(Value);
        CHECK(Color != FRenderViews::GetHashColor(Value + 1));
        CHECK((Color.R >= 64 && Color.G >= 64 && Color.B >= 64 && Color.A == 255));
    }
}

TEST_CASE("Each mesh of a frame carries its entity's number, so the Instances view keeps its color while others come and go")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Perspective);
    const MEntity First = World->CreateEntity("First");
    First.Add<FTransformComponent>();
    First.Add<FStaticMeshComponent>({.Mesh = FAssetId::New()});
    const MEntity Second = World->CreateEntity("Second");
    Second.Add<FTransformComponent>();
    Second.Add<FStaticMeshComponent>({.Mesh = FAssetId::New()});
    World->FixedUpdate(1.0f / 60.0f);
    const FRenderFrame Before = FRenderFrames::Build(*World, 1.0f, nullptr);
    REQUIRE(Before.Meshes.Num() == 2);

    World->DestroyEntity(First);
    World->FixedUpdate(1.0f / 60.0f);
    const FRenderFrame After = FRenderFrames::Build(*World, 1.0f, nullptr);
    REQUIRE(After.Meshes.Num() == 1);
    CHECK(After.Meshes[0].Id == Second.GetNumber());
    CHECK((Before.Meshes[0].Id == Second.GetNumber() || Before.Meshes[1].Id == Second.GetNumber()));
    CHECK(Before.Meshes[0].Id != Before.Meshes[1].Id);
}

TEST_CASE("A frame marks the meshes that moved in the last step, which the Moved view shows in its ramp's first color")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Perspective);
    const MEntity Mover = World->CreateEntity("Mover");
    Mover.Add<FTransformComponent>();
    Mover.Add<FStaticMeshComponent>({.Mesh = FAssetId::New()});
    const MEntity Still = World->CreateEntity("Still");
    Still.Add<FTransformComponent>();
    Still.Add<FStaticMeshComponent>({.Mesh = FAssetId::New()});
    World->FixedUpdate(1.0f / 60.0f);
    World->FixedUpdate(1.0f / 60.0f);
    Mover.Edit<FTransformComponent>().Local.Location = {0.0f, 0.0f, 3.0f};
    World->FixedUpdate(1.0f / 60.0f);

    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr);
    REQUIRE(Frame.Meshes.Num() == 2);
    int32 MovedCount = 0;
    for (const FRenderMesh& Mesh : Frame.Meshes)
    {
        MovedCount += Mesh.bMoved ? 1 : 0;
        CHECK(Mesh.bMoved == (Mesh.Transform.Location.Z == 3.0f));
    }
    CHECK(MovedCount == 1);

    CHECK(FRenderViews::FindMode("moved") == ESceneViewMode::Moved);
    const TArrayView<const FColor> Ramp = FRenderViews::GetRamp(ESceneViewMode::Moved);
    REQUIRE(Ramp.Num() == 2);
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    FRenderViews::AddViews(Debug);
    const FDebugCategory* const Category = Debug.FindCategory("moved");
    REQUIRE(Category != nullptr);
    REQUIRE(Category->Legend.Num() == 2);
    CHECK(Category->Legend[0].Color == Ramp[0]);
    CHECK(Category->Legend[0].Label == "Moved");
}

TEST_CASE("Frozen culling keeps the frozen view's planes, moved with the eye and the world's origin, and lets go when turned off or the world changes")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    FRenderViews::AddViews(Debug);
    Debug.SetShown(FRenderViews::FreezeCategory, true);
    const FVector2 Size{160.0f, 90.0f};
    FSceneView Frozen;
    Frozen.FieldOfView = 60.0f;
    Frozen.Rotation = FQuat::Identity();
    TOptional<FFrozenCulling> Kept;
    FRenderViews::FreezeCulling(&Debug, *World, Size, Frozen, Kept);
    REQUIRE(Kept.IsSet());
    CHECK(Frozen.CullViewProjection.IsSet());
    CHECK(Frozen.CullEyeOffset == FVector::Zero());

    // The far corners lie on the frustum's edges: at the far depth, half the shown height above the view's middle
    const float HalfHeight = std::tan(FMath::DegreesToRadians(30.0f)) * Kept.GetValue().Corners[4].X;
    CHECK(Kept.GetValue().Corners[4].Z == doctest::Approx(HalfHeight));

    // Inside the planes, for a place in the world seen from the eye of View
    const auto IsSeen = [](const FSceneView& View, FVector2 ViewportSize, const FVector& Place)
    {
        float Planes[6][4];
        FRenderViews::GetCullPlanes(View, MRenderer::GetViewProjection(View, ViewportSize), Planes);
        const FVector Relative = Place - View.Eye;
        for (const float (&Plane)[4] : Planes)
        {
            if (Plane[0] * Relative.X + Plane[1] * Relative.Y + Plane[2] * Relative.Z + Plane[3] < 0.0f)
            {
                return false;
            }
        }
        return true;
    };
    CHECK(IsSeen(Frozen, Size, {500.0f, 0.0f, 0.0f}));
    CHECK_FALSE(IsSeen(Frozen, Size, {-500.0f, 0.0f, 0.0f}));

    // The eye moves past and turns around: culling still sees what the frozen eye saw
    FSceneView Turned;
    Turned.Eye = {1000.0f, 0.0f, 0.0f};
    Turned.Rotation = FQuat::FromAxisAngle(FVector::Up(), FMath::Pi);
    FRenderViews::FreezeCulling(&Debug, *World, Size, Turned, Kept);
    CHECK(Turned.CullEyeOffset == FVector{1000.0f, 0.0f, 0.0f});
    CHECK(IsSeen(Turned, Size, {500.0f, 0.0f, 0.0f}));
    CHECK(IsSeen(Turned, Size, {1500.0f, 0.0f, 0.0f}));
    CHECK_FALSE(IsSeen(Turned, Size, {-500.0f, 0.0f, 0.0f}));

    // A new origin moves the world's places, the eye's and the frozen eye's alike
    World->ShiftOrigin({1000.0f, 0.0f, 0.0f});
    FSceneView Shifted = Turned;
    Shifted.Eye = {0.0f, 0.0f, 0.0f};
    Shifted.CullViewProjection.Reset();
    FRenderViews::FreezeCulling(&Debug, *World, Size, Shifted, Kept);
    CHECK(Shifted.CullEyeOffset == FVector{1000.0f, 0.0f, 0.0f});
    CHECK(IsSeen(Shifted, Size, {-500.0f, 0.0f, 0.0f}));
    CHECK_FALSE(IsSeen(Shifted, Size, {-1500.0f, 0.0f, 0.0f}));

    // Turned off, the view culls by what it sees itself
    FSceneView Free = Turned;
    Free.CullViewProjection.Reset();
    Debug.SetShown(FRenderViews::FreezeCategory, false);
    FRenderViews::FreezeCulling(&Debug, *World, Size, Free, Kept);
    CHECK_FALSE(Kept.IsSet());
    CHECK_FALSE(Free.CullViewProjection.IsSet());
    CHECK(IsSeen(Free, Size, {-500.0f, 0.0f, 0.0f}));
    CHECK_FALSE(IsSeen(Free, Size, {1500.0f, 0.0f, 0.0f}));

    // Another world shown in the same place freezes anew, where its eye is
    Debug.SetShown(FRenderViews::FreezeCategory, true);
    FRenderViews::FreezeCulling(&Debug, *World, Size, Frozen, Kept);
    TUniquePtr<MWorld> Other = MWorld::Create();
    FSceneView Elsewhere = Turned;
    Elsewhere.CullViewProjection.Reset();
    FRenderViews::FreezeCulling(&Debug, *Other, Size, Elsewhere, Kept);
    REQUIRE(Kept.IsSet());
    CHECK(Kept.GetValue().World == Other->GetSerial());
    CHECK(Elsewhere.CullEyeOffset == FVector::Zero());
}

TEST_CASE("The frozen culling overlay is registered with the views")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    FRenderViews::AddViews(Debug);
    const FDebugCategory* const Category = Debug.FindCategory(FRenderViews::FreezeCategory);
    REQUIRE(Category != nullptr);
    CHECK_FALSE(Category->bMode);
}

TEST_CASE("The debug shaders number the view modes as the engine does")
{
    const FStringView Directory = MShaderReloader::GetEngineShaderDirectory();
    if (Directory.IsEmpty())
    {
        return;
    }
    const TResult<FString> Text = FFileSystem::ReadTextFile(FString::Format("{}/DebugViews.slang", Directory));
    REQUIRE(Text.IsOk());
    const struct
    {
        FStringView Name;
        ESceneViewMode Mode;
    } Known[] = {
        {"DebugLit", ESceneViewMode::Lit},
        {"DebugUnlit", ESceneViewMode::Unlit},
        {"DebugLighting", ESceneViewMode::Lighting},
        {"DebugWireframe", ESceneViewMode::Wireframe},
        {"DebugComplexity", ESceneViewMode::Complexity},
        {"DebugDraws", ESceneViewMode::Draws},
        {"DebugInstances", ESceneViewMode::Instances},
        {"DebugMipLevels", ESceneViewMode::MipLevels},
        {"DebugShadowCascades", ESceneViewMode::ShadowCascades},
        {"DebugShadowRegions", ESceneViewMode::ShadowRegions},
        {"DebugMoved", ESceneViewMode::Moved},
    };
    for (const auto& Entry : Known)
    {
        const FString Line = FString::Format("public static const uint {} = {};", Entry.Name, static_cast<int32>(Entry.Mode));
        CAPTURE(Line);
        CHECK(Text.GetValue().Contains(Line));
    }
}
