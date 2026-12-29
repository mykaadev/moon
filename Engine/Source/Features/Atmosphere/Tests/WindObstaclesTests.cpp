#include "Atmosphere/Components/CWindComponent.h"
#include "Atmosphere/Libraries/LWindsLibrary.h"
#include "Atmosphere/Subsystems/SAtmosphereSubsystem.h"
#include "Atmosphere/Types/FWindSettings.h"
#include "Physics2D/Components/CCollider2DComponent.h"
#include "Physics2D/Subsystems/SPhysics2DSubsystem.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "Rendering/Libraries/LRenderFramesLibrary.h"
#include "Rendering/Types/FWindGrid.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Types/FScenePlane.h"

#include <doctest/doctest.h>

// Written by the build: register the components that the headers of each module define
void RegisterTypesOfAtmosphere(MComponentRegistry& Types);
void RegisterTypesOfPhysics2D(MComponentRegistry& Types);
void RegisterTypesOfPhysics3D(MComponentRegistry& Types);

TEST_CASE("The wind goes around and over a wall: calm behind it, faster beside and above it, and as before without one")
{
    MComponentRegistry Types;
    RegisterTypesOfAtmosphere(Types);
    RegisterTypesOfPhysics3D(Types);
    SAtmosphereSubsystem::RegisterSubsystem(Types);
    SPhysics3DSubsystem::RegisterSubsystem(Types);
    Types.RegisterSceneSettings<FWindSettings>();
    const TUniquePtr<MWorld> World = MWorld::Create(&Types, EWorldType::Game);
    const auto AddBox = [&World](FStringView Name, const FVector& Middle, const FVector& Size)
    {
        const FEntity Box = World->CreateEntity(Name);
        Box.AddComponent<CTransformComponent>().Local.Location = Middle;
        CCollider3DComponent& Collider = Box.AddComponent<CCollider3DComponent>();
        Collider.Shape = ECollider3DShape::Box;
        Collider.Size = Size;
        return Box;
    };
    AddBox("Ground", FVector(0.0f, 0.0f, -50.0f), FVector(4000.0f, 4000.0f, 100.0f));
    const FEntity Wind = World->CreateEntity("Wind");
    Wind.AddComponent<CTransformComponent>();
    Wind.AddComponent<CWindComponent>().Gusts = 0.0f;

    // The air follows the eye of a view, so each update shows one too
    FVector Eye;
    const auto Pass = [&World, &Eye](float Seconds)
    {
        FSceneView View;
        for (float Passed = 0.0f; Passed < Seconds; Passed += 0.05f)
        {
            World->FixedUpdate(0.05f);
            World->Update(0.05f);
            View = FSceneView();
            View.Eye = Eye;
            World->GetViews().Add(View.GetWorldView());
            LRenderFramesLibrary::AddLights(*World, View);
        }
        return View.Wind.GetValue();
    };
    const auto GetAir = [&World](float X, float Y, float Height = 100.0f)
    {
        return LWindsLibrary::GetVelocity(*World, FVector(X, Y, Height));
    };

    // Flat ground is no obstacle, and neither is its edge
    CHECK_FALSE(Pass(0.5f).Grids[1].IsValid());
    CHECK(GetAir(300.0f, 0.0f) == FVector(500.0f, 0.0f, 0.0f));

    const FEntity Wall = AddBox("Wall", FVector(0.0f, 0.0f, 150.0f), FVector(40.0f, 1000.0f, 300.0f));
    CHECK(Pass(10.0f).Grids[1].IsValid());
    CHECK(GetAir(300.0f, 0.0f).X < 200.0f);
    CHECK(LMathLibrary::Abs(GetAir(-80.0f, 0.0f).X) < 200.0f);
    CHECK(GetAir(300.0f, 850.0f).X > 505.0f);
    CHECK(GetAir(-150.0f, 400.0f).Y > 20.0f);
    CHECK(GetAir(-150.0f, -400.0f).Y < -20.0f);
    CHECK(GetAir(-100.0f, 0.0f, 250.0f).Z > 50.0f);
    CHECK(GetAir(300.0f, 0.0f, 700.0f).X > 505.0f);
    CHECK(GetAir(10000.0f, 0.0f) == FVector(500.0f, 0.0f, 0.0f));

    // It keeps its place when the origin of the world moves
    const FVector Behind = GetAir(300.0f, 0.0f);
    World->ShiftOrigin(FVector(5000.0f, 0.0f, 0.0f));
    CHECK(GetAir(300.0f - 5000.0f, 0.0f).X == doctest::Approx(Behind.X).epsilon(0.01));
    World->ShiftOrigin(FVector(-5000.0f, 0.0f, 0.0f));

    // Walls that lie on the first sides of the cells once these have followed the eye have no cell before them
    static constexpr float Moved = 1600.0f;
    static constexpr float Edge = Moved - 0.5f * static_cast<float>(FWindGrid::Across) * FWindGrid::CellSize;
    const FEntity Front = AddBox("Front", FVector(Edge, 0.0f, 150.0f), FVector(40.0f, 1000.0f, 300.0f));
    const FEntity Side = AddBox("Side", FVector(0.0f, Edge, 150.0f), FVector(1000.0f, 40.0f, 300.0f));
    CHECK(Pass(10.0f).Grids[1].IsValid());
    CHECK(GetAir(Edge + 150.0f, 0.0f).X < 300.0f);
    Eye = FVector(Moved, Moved, 0.0f);
    CHECK(Pass(1.0f).Grids[1].IsValid());
    CHECK(GetAir(300.0f, 0.0f).X < 300.0f);
    Eye = FVector();
    Front.SetActive(false);
    Side.SetActive(false);

    // Without the wall the air comes to rest, and then nothing changes the wind
    Wall.SetActive(false);
    CHECK_FALSE(Pass(60.0f).Grids[1].IsValid());
    CHECK(GetAir(300.0f, 0.0f) == FVector(500.0f, 0.0f, 0.0f));
    Wall.SetActive(true);
    CHECK(Pass(10.0f).Grids[1].IsValid());

    // A scene can turn it off
    const FEntity Settings = World->CreateEntity("Settings");
    Settings.AddComponent<CSceneSettingsComponent>();
    Settings.AddComponent<FWindSettings>().bFlowsAroundObstacles = false;
    CHECK_FALSE(Pass(0.1f).Grids[1].IsValid());
    CHECK(GetAir(300.0f, 0.0f) == FVector(500.0f, 0.0f, 0.0f));
}

TEST_CASE("The wind goes around the walls of a 2D scene, seen from above or from the side")
{
    MComponentRegistry Types;
    RegisterTypesOfAtmosphere(Types);
    RegisterTypesOfPhysics2D(Types);
    SAtmosphereSubsystem::RegisterSubsystem(Types);
    SPhysics2DSubsystem::RegisterSubsystem(Types);
    Types.RegisterSceneSettings<FWindSettings>();
    for (const EScenePlane Plane : {EScenePlane::TopDown, EScenePlane::Side})
    {
        const TUniquePtr<MWorld> World = MWorld::Create(&Types, EWorldType::Game);
        const FEntity Settings = World->CreateEntity("World Settings");
        CSceneSettingsComponent& Scene = Settings.AddComponent<CSceneSettingsComponent>();
        Scene.bFlat = true;
        Scene.Plane = Plane;

        // It blows to the right of the picture, at a wall that stands up in it
        const FEntity Wind = World->CreateEntity("Wind");
        Wind.AddComponent<CTransformComponent>().Local.Rotation = FQuat::FromAxisAngle(FVector::Up(), LMathLibrary::Pi * 0.5f);
        Wind.AddComponent<CWindComponent>().Gusts = 0.0f;
        const FEntity Wall = World->CreateEntity("Wall");
        CTransformComponent& Place = Wall.AddComponent<CTransformComponent>();
        Place.Local.Location = FScenePlane::Of(*World).FromPlane(FVector2(0.0f, 100.0f));
        Place.Local.Rotation = FScenePlane::Of(*World).FromPlaneAngle(0.0f);
        CCollider2DComponent& Collider = Wall.AddComponent<CCollider2DComponent>();
        Collider.Shape = ECollider2DShape::Box;
        Collider.Size = FVector2(40.0f, 1000.0f);
        for (int32 Step = 0; Step < 200; ++Step)
        {
            World->FixedUpdate(0.05f);
            World->Update(0.05f);
            FSceneView View;
            View.Eye = Plane == EScenePlane::Side ? FVector(-5000.0f, 0.0f, 0.0f) : FVector(0.0f, 0.0f, 5000.0f);
            World->GetViews().Add(View.GetWorldView());
            LRenderFramesLibrary::AddLights(*World, View);
        }
        const auto GetAir = [&World](float Right, float Up)
        {
            return LWindsLibrary::GetVelocity(*World, FScenePlane::Of(*World).FromPlane(FVector2(Right, Up))).Y;
        };
        CHECK(GetAir(300.0f, 100.0f) < 250.0f);
        CHECK(GetAir(3100.0f, 100.0f) > 400.0f);
    }
}
