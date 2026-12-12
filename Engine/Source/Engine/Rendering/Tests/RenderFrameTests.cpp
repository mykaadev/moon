#include "Components/Data/Components.h"
#include "Debug/MDebugCategories.h"
#include "Debug/MDebugDraw.h"
#include "FileSystem/Library/FFileSystem.h"
#include "Meshes/MeshesTypes.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"
#include "Rendering/Library/FRenderFrames.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MMeshTracker.h"
#include "Rendering/MRenderViews.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MShaderReloader.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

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

// A subsystem that shows one circle on the 2D plane in every frame
class MCircleShower final : public MSubsystem
{
public: // Functions
    /** Adds its circle */
    void AddDebugShapes(MWorld&, const MDebugDraw&, float, TArray<FDebugShape>& Out) const override
    {
        Out.Add({.Kind = EDebugShape::Circle, .Radius = 10.0f});
    }
};

TEST_CASE("A camera with perspective shows a 3D scene before any mesh is placed")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Perspective);
    World->RefreshTransforms();
    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr, nullptr);
    CHECK(Frame.bScene);
}

TEST_CASE("A flat 2D frame with no meshes and no lights draws no 3D scene")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Orthographic);
    World->RefreshTransforms();
    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr, nullptr);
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
    CHECK_FALSE(FRenderFrames::Build(*World, 1.0f, &Debug, nullptr).bScene);

    Debug.Point3D("ai.paths", {0.0f, 0.0f, 100.0f}, 0.0f, 9.0f, true);
    const FRenderFrame WithPoint = FRenderFrames::Build(*World, 1.0f, &Debug, nullptr);
#if ENGINE_BUILD_SHIPPING
    CHECK_FALSE(WithPoint.bScene);
    CHECK(WithPoint.DebugShapes.IsEmpty());
#else
    CHECK(WithPoint.bScene);
    REQUIRE(WithPoint.DebugShapes.Num() == 1);
    CHECK(WithPoint.DebugShapes[0].Kind == EDebugShape::Point3D);
    CHECK(WithPoint.DebugShapes[0].Thickness == doctest::Approx(9.0f));
    CHECK(WithPoint.DebugShapes[0].bOnTop);

    // The next step forgets the point; a line alone starts the scene too, tested against depth by default
    World->FixedUpdate(1.0f / 60.0f);
    Debug.Line3D("ai.paths", FVector::Zero(), {100.0f, 0.0f, 0.0f});
    const FRenderFrame WithLine = FRenderFrames::Build(*World, 1.0f, &Debug, nullptr);
    CHECK(WithLine.bScene);
    REQUIRE(WithLine.DebugShapes.Num() == 1);
    CHECK(WithLine.DebugShapes[0].Kind == EDebugShape::Line3D);
    CHECK_FALSE(WithLine.DebugShapes[0].bOnTop);
#endif
}

TEST_CASE("A frame lists the subsystems' debug shapes before gameplay's, and flat shapes leave the 3D scene off")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Orthographic);
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    World->AddSubsystem<MCircleShower>(ETickGroup::PrePhysics);
    World->FixedUpdate(1.0f / 60.0f);
    Debug.SetShown("ai.paths", true);
    Debug.Line("ai.paths", FVector::Zero(), {100.0f, 0.0f, 0.0f});
    World->RefreshTransforms();

    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, &Debug, nullptr);
    CHECK_FALSE(Frame.bScene);
#if ENGINE_BUILD_SHIPPING
    CHECK(Frame.DebugShapes.IsEmpty());
#else
    REQUIRE(Frame.DebugShapes.Num() == 2);
    CHECK(Frame.DebugShapes[0].Kind == EDebugShape::Circle);
    CHECK(Frame.DebugShapes[1].Kind == EDebugShape::Line);
#endif
}

TEST_CASE("Two shining directional lights are reported as several suns; one is not")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Perspective);
    FRenderFrameTestLibrary::AddSun(*World, 100000.0f);
    World->RefreshTransforms();
    CHECK_FALSE(FRenderFrames::Build(*World, 1.0f, nullptr, nullptr).bSeveralSuns);

    FRenderFrameTestLibrary::AddSun(*World, 0.3f);
    World->RefreshTransforms();
    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr, nullptr);
    CHECK(Frame.bSeveralSuns);
    CHECK(Frame.Scene.SunLight.R == doctest::Approx(100000.0f));
}

TEST_CASE("Of two active sky lights the brightest lights the frame, with its ground, and several skies are reported")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Perspective);
    const MEntity Day = World->CreateEntity("Day");
    Day.Add<FSkyLightComponent>(
        {.Luminance = 5000.0f, .Color = FColor::White(), .GroundColor = FColor::FromHex(0xFFFFFF)});
    World->RefreshTransforms();
    const FRenderFrame One = FRenderFrames::Build(*World, 1.0f, nullptr, nullptr);
    CHECK_FALSE(One.bSeveralSkies);
    CHECK(One.Scene.SkyLight.G == doctest::Approx(5000.0f));
    CHECK(One.Scene.GroundAlbedo.G == doctest::Approx(1.0f));

    const MEntity Night = World->CreateEntity("Night");
    Night.Add<FSkyLightComponent>(
        {.Luminance = 0.001f, .Color = FColor::White(), .GroundColor = FColor::FromHex(0x000000)});
    World->RefreshTransforms();
    const FRenderFrame Two = FRenderFrames::Build(*World, 1.0f, nullptr, nullptr);
    CHECK(Two.bSeveralSkies);
    CHECK(Two.Scene.SkyLight.G == doctest::Approx(5000.0f));
    CHECK(Two.Scene.GroundAlbedo.G == doctest::Approx(1.0f));
}

TEST_CASE("A frame takes the camera's exposure and the sun's shadow settings whole, as scene files write them")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Camera = World->CreateEntity("Camera");
    Camera.Add<FTransformComponent>();
    FCameraComponent Lens{.Projection = ECameraProjection::Perspective};
    REQUIRE(FPropertyText::Read(FReflection::GetStruct<FCameraComponent>(), &Lens,
        "Exposure.bAutomatic = false\nExposure.ExposureValue = 7.0\nExposure.Tonemapper = \"PbrNeutral\"\n")
            .IsOk());
    Camera.Add<FCameraComponent>(Lens);
    const MEntity Sun = World->CreateEntity("Sun");
    Sun.Add<FTransformComponent>();
    FDirectionalLightComponent Light;
    REQUIRE(FPropertyText::Read(FReflection::GetStruct<FDirectionalLightComponent>(), &Light,
        "Shadows.Distance = 150000.0\nShadows.CascadeCount = 2\n")
            .IsOk());
    Sun.Add<FDirectionalLightComponent>(Light);
    World->RefreshTransforms();

    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr, nullptr);
    CHECK_FALSE(Frame.Scene.Exposure.bAutomatic);
    CHECK(Frame.Scene.Exposure.ExposureValue == doctest::Approx(7.0f));
    CHECK(Frame.Scene.Exposure.Tonemapper == ETonemapper::PbrNeutral);
    CHECK(Frame.Scene.Shadows.Distance == doctest::Approx(150000.0f));
    CHECK(Frame.Scene.Shadows.CascadeCount == 2);
    CHECK(Frame.Scene.Shadows.DepthBias == doctest::Approx(FShadowSettings{}.DepthBias));
}

TEST_CASE("Complexity adds one step of its ramp per layer, each channel stopping at full, on black, with a legend of "
          "layer counts")
{
    const TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();
    const MRenderViews& Views = Registries->Get<MRenderViews>();
    REQUIRE(Views.FindMode("Complexity").Output == ESceneViewMode::Complexity);
    CHECK(Views.FindMode("no such view").Output == ESceneViewMode::Lit);
    const TArrayView<const FColor> Ramp = Views.FindMode("complexity").Ramp;
    REQUIRE(Ramp.Num() == 1);
    CHECK(Views.FindMode("lit").Ramp.Num() == 0);

    // One layer is the step itself, two are twice it, and enough layers are white
    const FColor Step = Ramp[0];
    CHECK(FRenderViews::GetComplexityColor(0) == FColor::Black());
    CHECK(FRenderViews::GetComplexityColor(1) == Step);
    CHECK(FRenderViews::GetComplexityColor(2)
        == FColor{static_cast<uint8>(Step.R * 2), static_cast<uint8>(Step.G * 2), static_cast<uint8>(Step.B * 2), 255});
    CHECK(FRenderViews::GetComplexityColor(64) == FColor::White());
    CHECK(Views.FindMode("").Output == ESceneViewMode::Lit);
    CHECK(FRenderViews::GetBackground(ESceneViewMode::Complexity, FColor::Red()) == FColor::Black());
    CHECK(FRenderViews::GetBackground(ESceneViewMode::Lit, FColor::Red()) == FColor::Red());

    TUniquePtr<MWorld> World = MWorld::Create();
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    Debug.AddCategories(Registries->Get<MDebugCategories>());
    const FDebugCategory* const Category = Debug.FindCategory("complexity");
    REQUIRE(Category != nullptr);
    CHECK(Category->bMode);
    REQUIRE(Category->Legend.Num() == 7);
    CHECK(Category->Legend[0].Color == Step);
    CHECK(Category->Legend[6].Label == "64+");
}

TEST_CASE("A frame draws in the mode its debug draw has on, with the mode's ramp; lit without views")
{
    const TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();
    const MRenderViews& Views = Registries->Get<MRenderViews>();
    TUniquePtr<MWorld> World = MWorld::Create();
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    Debug.AddCategories(Registries->Get<MDebugCategories>());
    Debug.SetShown("mips", true);
    World->RefreshTransforms();

    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, &Debug, &Views);
    CHECK(Frame.Scene.ViewMode == ESceneViewMode::MipLevels);
    CHECK(Frame.Scene.Ramp.Num() == Views.FindMode("mips").Ramp.Num());
    CHECK(FRenderFrames::Build(*World, 1.0f, &Debug, nullptr).Scene.ViewMode == ESceneViewMode::Lit);
}

TEST_CASE("A mode added to the views is also a View Mode category with its bar place and legend")
{
    MRegistries Registries;
    Registries.Add<MDebugCategories>();
    Registries.Add<MRenderViews>();
    static constexpr FColor Colors[] = {FColor::FromHex(0x112233), FColor::FromHex(0x445566)};
    static constexpr FStringView Labels[] = {"Near", "Far"};
    FRenderViews::AddMode(
        Registries, {.Name = "test.depth", .Label = "Test Depth", .Output = ESceneViewMode::Lod, .Ramp = Colors, .Labels = Labels}, 9);

    CHECK(Registries.Get<MRenderViews>().FindMode("test.depth").Output == ESceneViewMode::Lod);
    const FDebugCategory* const Category = Registries.Get<MDebugCategories>().Find(FName::FromRuntime("test.depth"));
    REQUIRE(Category != nullptr);
    CHECK(Category->bMode);
    CHECK(Category->Group == MRenderViews::Group);
    CHECK(Category->BarOrder == 9);
    REQUIRE(Category->Legend.Num() == 2);
    CHECK(Category->Legend[1].Label == "Far");
}

TEST_CASE("The mip level, shadow cascade and shadow region views have one ramp color per value, named in their legends")
{
    const TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();
    const MRenderViews& Views = Registries->Get<MRenderViews>();
    TUniquePtr<MWorld> World = MWorld::Create();
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    Debug.AddCategories(Registries->Get<MDebugCategories>());

    // Eight mip levels, the last standing for every smaller one, then the color of surfaces with no texture
    REQUIRE(Views.FindMode("mips").Output == ESceneViewMode::MipLevels);
    const TArrayView<const FColor> Mips = Views.FindMode("mips").Ramp;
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

    // One color per cascade, four for where a pixel lies in the kept cascade, and one for casters moving lately
    REQUIRE(Views.FindMode("cascades").Output == ESceneViewMode::ShadowCascades);
    CHECK(Views.FindMode("cascades").Ramp.Num() == 4);
    REQUIRE(Views.FindMode("shadow.regions").Output == ESceneViewMode::ShadowRegions);
    CHECK(Views.FindMode("shadow.regions").Ramp.Num() == 5);
    const FDebugCategory* const Regions = Debug.FindCategory("shadow.regions");
    REQUIRE(Regions != nullptr);
    CHECK(Regions->bMode);
    REQUIRE(Regions->Legend.Num() == 5);
    CHECK(Regions->Legend[3].Label == "Redrawn");
    CHECK(Regions->Legend[4].Label == "Moving caster");
}

TEST_CASE("The Draws and Instances views give each value a lasting color of its own, never dark")
{
    const TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();
    const MRenderViews& Views = Registries->Get<MRenderViews>();
    CHECK(Views.FindMode("draws").Output == ESceneViewMode::Draws);
    CHECK(Views.FindMode("instances").Output == ESceneViewMode::Instances);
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

TEST_CASE("Each kept mesh carries its entity's number, so the Instances view keeps its color while others come and go")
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
    MMeshTracker Tracker;
    TArray<FRenderMesh> Before;
    TArray<int32> Removed;
    (void)Tracker.Gather(*World, 1.0f, Before, Removed);
    REQUIRE(Before.Num() == 2);
    CHECK((Before[0].Id == Second.GetNumber() || Before[1].Id == Second.GetNumber()));
    CHECK(Before[0].Id != Before[1].Id);

    World->DestroyEntity(First);
    World->FixedUpdate(1.0f / 60.0f);
    World->FixedUpdate(1.0f / 60.0f);
    TArray<FRenderMesh> After;
    (void)Tracker.Gather(*World, 1.0f, After, Removed);
    CHECK(Removed.Num() == 1);
    CHECK(Tracker.GetCount() == 1);
    REQUIRE(After.Num() == 1);
    CHECK(After[0].Id == Second.GetNumber());
}

TEST_CASE(
    "Kept meshes are marked when they moved in the last step, which the Moved view shows in its ramp's first color")
{
    const TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();
    const MRenderViews& Views = Registries->Get<MRenderViews>();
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

    MMeshTracker Tracker;
    TArray<FRenderMesh> Meshes;
    TArray<int32> Removed;
    (void)Tracker.Gather(*World, 1.0f, Meshes, Removed);
    REQUIRE(Meshes.Num() == 2);
    int32 MovedCount = 0;
    for (const FRenderMesh& Mesh : Meshes)
    {
        MovedCount += Mesh.bMoved ? 1 : 0;
        CHECK(Mesh.bMoved == (Mesh.Transform.Location.Z == 3.0f));
    }
    CHECK(MovedCount == 1);

    CHECK(Views.FindMode("moved").Output == ESceneViewMode::Moved);
    const TArrayView<const FColor> Ramp = Views.FindMode("moved").Ramp;
    REQUIRE(Ramp.Num() == 2);
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    Debug.AddCategories(Registries->Get<MDebugCategories>());
    const FDebugCategory* const Category = Debug.FindCategory("moved");
    REQUIRE(Category != nullptr);
    REQUIRE(Category->Legend.Num() == 2);
    CHECK(Category->Legend[0].Color == Ramp[0]);
    CHECK(Category->Legend[0].Label == "Moved");
}

TEST_CASE("Frozen culling keeps the frozen view's planes, moved with the eye and the world's origin, and lets go when "
          "turned off or the world changes")
{
    const TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();
    TUniquePtr<MWorld> World = MWorld::Create();
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    Debug.AddCategories(Registries->Get<MDebugCategories>());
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
    const float HalfHeight = FMath::Tan(FMath::DegreesToRadians(30.0f)) * Kept.GetValue().Corners[4].X;
    CHECK(Kept.GetValue().Corners[4].Z == doctest::Approx(HalfHeight));

    // Inside the planes, for a place in the world seen from the eye of View
    const auto IsSeen = [](const FSceneView& View, FVector2 ViewportSize, const FVector& Place)
    {
        const FVector Relative = Place - View.Eye;
        for (const FPlane& Plane : FRenderViews::GetCullPlanes(View, View.GetViewProjection(ViewportSize)))
        {
            if (Plane.GetDistance(Relative) < 0.0f)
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
    const TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();
    TUniquePtr<MWorld> World = MWorld::Create();
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    Debug.AddCategories(Registries->Get<MDebugCategories>());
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
        {"DebugLod", ESceneViewMode::Lod},
        {"DebugUploaded", ESceneViewMode::Uploaded},
        {"DebugOcclusion", ESceneViewMode::Occlusion},
    };
    for (const auto& Entry : Known)
    {
        const FString Line =
            FString::Format("public static const uint {} = {};", Entry.Name, static_cast<int32>(Entry.Mode));
        CAPTURE(Line);
        CHECK(Text.GetValue().Contains(Line));
    }
}

TEST_CASE("A frame gathers the point and spot lights of active entities, each spot along its entity's forward axis")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Bulb = World->CreateEntity("Bulb");
    FTransform Above;
    Above.Location = {0.0f, 0.0f, 300.0f};
    Bulb.Add<FTransformComponent>({.Local = Above});
    Bulb.Add<FPointLightComponent>({.Intensity = 100.0f, .Color = FColor::White(), .Range = 0.0f});
    const MEntity Torch = World->CreateEntity("Torch");
    FTransform Turned;
    Turned.Rotation = FQuat::FromAxisAngle(FVector::Up(), FMath::DegreesToRadians(90.0f));
    Torch.Add<FTransformComponent>({.Local = Turned});
    Torch.Add<FSpotLightComponent>({.Intensity = 500.0f,
        .Color = FColor::White(),
        .Range = 2000.0f,
        .InnerConeAngle = 20.0f,
        .OuterConeAngle = 30.0f});
    const MEntity Off = World->CreateEntity("Off");
    Off.Add<FTransformComponent>();
    Off.Add<FPointLightComponent>();
    Off.SetActive(false);
    const MEntity Dark = World->CreateEntity("Dark");
    Dark.Add<FTransformComponent>();
    Dark.Add<FPointLightComponent>({.Intensity = 0.0f});
    World->RefreshTransforms();

    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr, nullptr);
    REQUIRE(Frame.Lights.Num() == 2);
    const FRenderLight& Point = Frame.Lights[0];
    CHECK(Point.Position.Equals({0.0f, 0.0f, 300.0f}, 0.001f));
    CHECK(Point.Intensity.G == doctest::Approx(100.0f));
    CHECK(Point.Range == doctest::Approx(1000.0f));
    CHECK(Point.CosOuter < -1.0f);
    const FRenderLight& Spot = Frame.Lights[1];
    CHECK(Spot.Direction.Equals(FVector::Right(), 0.001f));
    CHECK(Spot.Range == doctest::Approx(2000.0f));
    CHECK(Spot.CosInner == doctest::Approx(FMath::Cos(FMath::DegreesToRadians(20.0f))));
    CHECK(Spot.CosOuter == doctest::Approx(FMath::Cos(FMath::DegreesToRadians(30.0f))));

    // A filter leaves out the lights of the entities it turns down, as the editor does for hidden ones
    TArray<FRenderLight> Shown;
    FRenderFrames::AddLocalLights(*World, 1.0f, Shown, [Torch](MEntity Entity)
    {
        return Entity != Torch;
    });
    REQUIRE(Shown.Num() == 1);
    CHECK(Shown[0].CosOuter < -1.0f);
}

TEST_CASE("A frame draws the reach of its lights and the cascade volumes only while their categories are shown")
{
    const TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();
    TUniquePtr<MWorld> World = MWorld::Create();
    MDebugDraw Debug;
    Debug.AddCategories(Registries->Get<MDebugCategories>());
    CHECK_FALSE(FRenderFrames::Build(*World, 1.0f, &Debug, nullptr).bLightRanges);
    Debug.SetShown(FRenderViews::RangesCategory, true);
    CHECK(FRenderFrames::Build(*World, 1.0f, &Debug, nullptr).bLightRanges);
    CHECK_FALSE(FRenderFrames::Build(*World, 1.0f, &Debug, nullptr).Scene.bCascadeVolumes);
    Debug.SetShown(FRenderViews::VolumesCategory, true);
    CHECK(FRenderFrames::Build(*World, 1.0f, &Debug, nullptr).Scene.bCascadeVolumes);
}

TEST_CASE(
    "The lamps inside a mesh follow its transform at their own brightness, and none shine at an emissive scale of 0")
{
    const FMeshLight Lamps[] = {
        {.Position = {100.0f, 0.0f, 0.0f},
            .Direction = FVector::Forward(),
            .Color = {1.0f, 0.5f, 0.25f, 1.0f},
            .Intensity = 200.0f,
            .Range = 500.0f,
            .InnerConeAngle = 10.0f,
            .OuterConeAngle = 20.0f},
        {.Intensity = 50.0f},
    };
    FRenderMesh Mesh{.Transform = {.Location = {0.0f, 0.0f, 1000.0f},
                         .Rotation = FQuat::FromAxisAngle(FVector::Up(), FMath::DegreesToRadians(90.0f)),
                         .Scale = {2.0f, 2.0f, 2.0f}},
        .EmissiveScale = 3.0f};
    TArray<FRenderLight> Lights;
    FRenderFrames::AddMeshLights(Lamps, Mesh, Lights);
    REQUIRE(Lights.Num() == 2);
    CHECK(Lights[0].Position.Equals({0.0f, 200.0f, 1000.0f}, 0.01f));
    CHECK(Lights[0].Direction.Equals(FVector::Right(), 0.001f));
    CHECK(Lights[0].Intensity.R == doctest::Approx(200.0f));
    CHECK(Lights[0].Intensity.B == doctest::Approx(50.0f));
    CHECK(Lights[0].Range == doctest::Approx(500.0f));
    CHECK(Lights[0].CosOuter == doctest::Approx(FMath::Cos(FMath::DegreesToRadians(20.0f))));
    CHECK(Lights[1].Intensity.G == doctest::Approx(50.0f));
    CHECK(Lights[1].CosOuter < -1.0f);

    Mesh.EmissiveScale = 0.0f;
    Lights.SetNum(0);
    FRenderFrames::AddMeshLights(Lamps, Mesh, Lights);
    CHECK(Lights.IsEmpty());
}

TEST_CASE("A light's range is resolved once, and its cone always fades from inside out: inner past outer, a cone of 0 "
          "and a cone past a half ball are kept in bounds")
{
    const FMeshLight Lamps[] = {
        {.Intensity = 400.0f, .Range = 0.0f, .InnerConeAngle = 40.0f, .OuterConeAngle = 30.0f},
        {.Intensity = 400.0f, .Range = 250.0f, .InnerConeAngle = 0.0f, .OuterConeAngle = 0.0f},
        {.Intensity = 400.0f, .Range = 250.0f, .InnerConeAngle = 100.0f, .OuterConeAngle = 120.0f},
        {.Intensity = 400.0f, .Range = 250.0f, .InnerConeAngle = 0.0f, .OuterConeAngle = 180.0f},
    };
    TArray<FRenderLight> Lights;
    FRenderFrames::AddMeshLights(Lamps, FRenderMesh{}, Lights);
    REQUIRE(Lights.Num() == 4);
    CHECK(Lights[0].Range == doctest::Approx(2000.0f));
    CHECK(Lights[1].Range == doctest::Approx(250.0f));
    for (int32 Index = 0; Index < 3; ++Index)
    {
        CAPTURE(Index);
        CHECK_FALSE(FMath::IsNaN(Lights[Index].CosInner));
        CHECK_FALSE(FMath::IsNaN(Lights[Index].CosOuter));
        CHECK(Lights[Index].CosOuter >= -1.0f);
        CHECK(Lights[Index].CosInner >= Lights[Index].CosOuter + 0.9e-4f);
    }
    CHECK(Lights[0].CosInner == doctest::Approx(FMath::Cos(FMath::DegreesToRadians(30.0f))));
    CHECK(Lights[1].CosInner == doctest::Approx(1.0f));
    CHECK(Lights[2].CosInner == doctest::Approx(0.0f));
    CHECK(Lights[3].CosOuter < -1.0f);
}
