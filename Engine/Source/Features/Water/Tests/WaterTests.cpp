#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Rendering/Types/RenderingTypes.h"
#include "Water/Components/CFloatingComponent.h"
#include "Water/Components/CWaterComponent.h"
#include "Water/Subsystems/SWaterSubsystem.h"
#include "Water/Types/FFloatingEvents.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Libraries/LGeneratedChildrenLibrary.h"
#include "World/Objects/MSession.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Objects/MWorld.h"
#include "World/Splines/Components/CSplineComponent.h"
#include "World/Splines/Types/FSplinePoint.h"

#include <doctest/doctest.h>

// A world with water over an empty content folder
class MWaterTest final
{
public: // Functions
    /** Makes the folder, the session and the world */
    MWaterTest()
        : Path(LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid())))
    {
        REQUIRE(LFileSystemLibrary::CreateDirectories(Path).IsOk());
        FAssetsAssetTypes::Register(Types);
        Registry = MAssetRegistry::Create(Path, Types).StealValue();
        Loader = MakeUnique<MAssetLoader>(*Registry, nullptr);
        Session.Seed(*Registry);
        Session.Seed(*Loader);
        Session.Start();
        World = MWorld::Create(nullptr, EWorldType::Game, &Session);
        Waters = &World->AddSubsystem<SWaterSubsystem>(ETickGroup::PrePhysics);
    }

    /** Deletes the folder */
    ~MWaterTest()
    {
        World.Reset();
        Session.Stop();
        (void)LFileSystemLibrary::DeleteDirectoryRecursively(Path);
    }

    /** Water of Body at Place, along a spline through Points */
    template <typename BodyType>
    [[nodiscard]] FEntity Add(const BodyType& Body, const FVector& Place, const TArray<FSplinePoint>& Points = {}) const
    {
        const FEntity Entity = World->CreateEntity("Water");
        Entity.AddComponent<CTransformComponent>().Local.Location = Place;
        CWaterComponent Water;
        Water.Body = Body;
        Entity.AddComponent(Water);
        if (!Points.IsEmpty())
        {
            Entity.AddComponent<CSplineComponent>().Points = Points;
        }
        return Entity;
    }

    /** Takes a few steps, each in a frame of its own */
    void Step() const
    {
        for (int32 Index = 0; Index < 3; ++Index)
        {
            World->FixedUpdate(1.0f / 60.0f);
            World->Update(1.0f / 60.0f);
        }
    }

    /** The mesh of the first piece of Water */
    [[nodiscard]] TSharedPtr<const FMeshData> GetMesh(FEntity Water) const
    {
        const TArray<FEntity> Children = LGeneratedChildrenLibrary::Gather(Water);
        REQUIRE(!Children.IsEmpty());
        return Loader->LoadMeshData(Children[0].GetComponent<CStaticMeshComponent>().Mesh).GetValue();
    }

    /** The area of the triangles of Mesh seen from above; below 0 when they face down */
    [[nodiscard]] static float GetArea(const FMeshData& Mesh)
    {
        float Area = 0.0f;
        for (int32 First = 0; First + 2 < static_cast<int32>(Mesh.Sections[0].IndexCount); First += 3)
        {
            const FVector A = Mesh.Vertices[static_cast<int32>(Mesh.Indices[First])].Position;
            const FVector B = Mesh.Vertices[static_cast<int32>(Mesh.Indices[First + 1])].Position;
            const FVector C = Mesh.Vertices[static_cast<int32>(Mesh.Indices[First + 2])].Position;
            Area -= FVector::CrossProduct(B - A, C - A).Z * 0.5f;
        }
        return Area;
    }

public: // Variables
    /** The content folder */
    FString Path;

    /** What the session holds */
    MAssetTypeRegistry Types;
    TUniquePtr<MAssetRegistry> Registry;
    TUniquePtr<MAssetLoader> Loader;
    MSession Session;

    /** The world and its water */
    TUniquePtr<MWorld> World;
    SWaterSubsystem* Waters = nullptr;
};

// The simplest physics there is: one crate that falls and turns by the forces on it
class MCrateSolids final : public ISolids
{
public: // Functions
    [[nodiscard]] TOptional<FSolidHit> FindSolid(const FVector&, const FVector&) const override { return {}; }
    [[nodiscard]] TOptional<FVector> FindLastStill(const FVector&, const FVector&) const override { return {}; }
    [[nodiscard]] uint64 GetStillNumber(const FVector&, const FVector&) const override { return 0; }
    [[nodiscard]] bool MayHaveSolid(const FVector&, const FVector&) const override { return false; }
    [[nodiscard]] TOptional<FLooseBody> FindLooseBody(FEntity Entity) const override { return Entity == Crate ? Body : TOptional<FLooseBody>(); }
    void AddForceAt(FEntity, const FVector& Force, const FVector& Point) override
    {
        Pushes += Force;
        Twist += FVector::CrossProduct(Point - Body.Middle, Force);
    }

    /** Moves the crate on, which weighs as much as its box is large */
    void Step(const FVector& Gravity, float DeltaTime)
    {
        const FVector Size = Body.Max - Body.Min;
        const float Inertia = Body.Mass * Size.LengthSquared() / 18.0f;
        Body.Velocity += (Gravity + Pushes / Body.Mass) * DeltaTime;
        Body.Turning += Twist / Inertia * (DeltaTime * LMathLibrary::RadiansToDegrees(1.0f));
        Body.Middle += Body.Velocity * DeltaTime;
        Body.Place.Location = Body.Middle;
        const float Turned = Body.Turning.Length() * LMathLibrary::DegreesToRadians(1.0f) * DeltaTime;
        if (Turned > 0.0f)
        {
            Body.Place.Rotation = (FQuat::FromAxisAngle(Body.Turning.GetSafeNormal(), Turned) * Body.Place.Rotation).GetNormalized();
        }
        Pushes = FVector();
        Twist = FVector();
    }

public: // Variables
    /** The crate, and what pushes and turns it in this step */
    FEntity Crate;
    FLooseBody Body;
    FVector Pushes;
    FVector Twist;
};

// Counts how often its entity comes into water and leaves it
class BSplashBehavior final : public BBehavior
{
public: // Functions
    void OnStart() override
    {
        FFloatingEvents& Events = GetEntity().FindOrAddComponent<FFloatingEvents>();
        Events.OnEnterWater.Add(this, &BSplashBehavior::OnEnter);
        Events.OnLeaveWater.Add(this, &BSplashBehavior::OnLeave);
    }

public: // Variables
    /** How often, and how fast it fell in the last time */
    int32 Entered = 0;
    int32 Left = 0;
    float Fell = 0.0f;

private: // Functions
    /** Counts a touch */
    void OnEnter(const FWaterTouch& Touch)
    {
        ++Entered;
        Fell = -Touch.Velocity.Z;
    }

    /** Counts that it left */
    void OnLeave() { ++Left; }
};

TEST_CASE("A crate floats as deep as it says, turns upright, drifts with a river and tells when it falls in, in 3D and in 2D")
{
    MWaterTest Test;
    MCrateSolids Solids;
    Test.World->GetSolids().Add(Solids);
    FWaterRectangle Rectangle;
    Rectangle.Size = FVector2(1000.0f, 1000.0f);
    const FEntity Pool = Test.Add(Rectangle, FVector::Zero());
    Pool.EditComponent<CWaterComponent>().Look.WaveHeight = 0.0f;
    const FEntity River = Test.Add(FWaterRiver(), FVector(0.0f, 5000.0f, 0.0f), {FSplinePoint(FVector::Zero()), FSplinePoint(FVector(90000.0f, 0.0f, 0.0f))});
    River.EditComponent<CWaterComponent>().Look.WaveHeight = 0.0f;
    River.EditComponent<CWaterComponent>().Look.Flow = 200.0f;
    Solids.Crate = Test.World->CreateEntity("Crate");
    Solids.Crate.AddComponent<CTransformComponent>();
    Solids.Crate.AddComponent<CFloatingComponent>().UnderWater = 0.25f;
    const BSplashBehavior& Splash = Solids.Crate.AddBehavior<BSplashBehavior>();
    const auto Drop = [&](const FVector& Place, const FVector& Half, const FQuat& Turn)
    {
        Solids.Body = FLooseBody();
        Solids.Body.Mass = 20.0f;
        Solids.Body.Min = -Half;
        Solids.Body.Max = Half;
        Solids.Body.Middle = Place;
        Solids.Body.Place = FTransform(Place, Turn);
        static constexpr float Step = 1.0f / 60.0f;
        for (int32 Index = 0; Index < 1200; ++Index)
        {
            Test.World->FixedUpdate(Step);
            Test.World->Update(Step);
            Solids.Step(FVector(0.0f, 0.0f, -980.0f), Step);
        }
    };

    // A flat raft, thrown in askew. A quarter of it is under water in the end
    Drop(FVector(0.0f, 0.0f, 300.0f), FVector(100.0f, 100.0f, 20.0f), FQuat::FromAxisAngle(FVector::Forward(), 0.6f));
    CHECK(Solids.Body.Place.Location.Z == doctest::Approx(10.0f).epsilon(0.05));
    CHECK(Solids.Body.Place.Rotation.RotateVector(FVector::Up()).Z > 0.999f);
    CHECK(Splash.Entered == Splash.Left + 1);
    CHECK(Splash.Entered >= 1);

    // The river takes it along
    Drop(FVector(1000.0f, 5000.0f, 0.0f), FVector(50.0f, 50.0f, 50.0f), FQuat());
    CHECK(Solids.Body.Velocity.X == doctest::Approx(200.0f).epsilon(0.02));

    // What is heavier than water goes down
    Solids.Crate.EditComponent<CFloatingComponent>().UnderWater = 1.5f;
    Drop(FVector::Zero(), FVector(50.0f, 50.0f, 50.0f), FQuat());
    CHECK(Solids.Body.Place.Location.Z < -1000.0f);

    // Flat, in a 2D scene that shows the same pool from the side
    const FEntity Settings = Test.World->CreateEntity("Settings");
    Settings.AddComponent<CSceneSettingsComponent>().bFlat = true;
    Settings.EditComponent<CSceneSettingsComponent>().Plane = EScenePlane::Side;
    Solids.Crate.EditComponent<CFloatingComponent>().UnderWater = 0.75f;
    Drop(FVector(0.0f, 0.0f, 100.0f), FVector(0.0f, 100.0f, 20.0f), FQuat::FromAxisAngle(FVector::Forward(), -0.4f));
    CHECK(Solids.Body.Place.Location.Z == doctest::Approx(-10.0f).epsilon(0.05));
    CHECK(Solids.Body.Place.Rotation.RotateVector(FVector::Up()).Z > 0.999f);
}

TEST_CASE("A river runs down its spline in pieces, and moving its end builds only the pieces near it")
{
    MWaterTest Test;
    const FEntity River = Test.Add(FWaterRiver(), FVector::Zero(),
        {FSplinePoint(FVector(0.0f, 0.0f, 1000.0f)), FSplinePoint(FVector(10000.0f, 0.0f, 500.0f)),
            FSplinePoint(FVector(20000.0f, 0.0f, 0.0f)), FSplinePoint(FVector(30000.0f, 0.0f, 0.0f))});
    {
        CWaterComponent& Water = River.EditComponent<CWaterComponent>();
        Water.Look.Flow = 150.0f;
        Water.Level = -20.0f;
    }
    Test.Step();
    const TOptional<FWaterSurface> Found = Test.Waters->FindSurface(FVector(10000.0f, 100.0f, 0.0f));
    REQUIRE(Found.IsSet());
    CHECK(Found.GetValue().Location.Z == doctest::Approx(480.0f).epsilon(0.01));
    CHECK(Found.GetValue().Velocity.X > 140.0f);
    CHECK(Found.GetValue().Velocity.Z < 0.0f);
    CHECK_FALSE(Test.Waters->FindSurface(FVector(10000.0f, 400.0f, 0.0f)).IsSet());

    // Each piece faces up, and all of them stay where they were when nothing changed
    const TArray<FEntity> Children = LGeneratedChildrenLibrary::Gather(River);
    REQUIRE(Children.Num() == 5);
    CHECK(MWaterTest::GetArea(*Test.GetMesh(River)) > 0.0f);
    const FAssetId First = Children[0].GetComponent<CStaticMeshComponent>().Mesh;
    River.EditComponent<CSplineComponent>().Points.Last().Width = 900.0f;
    Test.Step();
    CHECK(Children[0].GetComponent<CStaticMeshComponent>().Mesh == First);
    CHECK(Test.Waters->FindSurface(FVector(29990.0f, 500.0f, 0.0f)).IsSet());
}

TEST_CASE("The water that a point is in is the one with the lowest surface over it")
{
    MWaterTest Test;
    FWaterRectangle Rectangle;
    Rectangle.Size = FVector2(1000.0f, 1000.0f);
    const FEntity Low = Test.Add(Rectangle, FVector::Zero());
    const FEntity High = Test.Add(Rectangle, FVector(0.0f, 0.0f, 1000.0f));
    Test.Step();
    CHECK(Test.Waters->FindSurface(FVector(0.0f, 0.0f, -10.0f)).GetValue().Location.Z == doctest::Approx(0.0f));
    CHECK(Test.Waters->FindSurface(FVector(0.0f, 0.0f, 600.0f)).GetValue().Location.Z == doctest::Approx(1000.0f));
    CHECK(Test.Waters->FindSurface(FVector(0.0f, 0.0f, 2000.0f)).GetValue().Location.Z == doctest::Approx(1000.0f));
    CHECK_FALSE(Test.Waters->FindSurface(FVector(600.0f, 0.0f, 0.0f)).IsSet());

    // A lake without a spline, and one that was switched off, show nothing
    High.SetActive(false);
    Low.EditComponent<CWaterComponent>().Body = FWaterLake();
    Test.Step();
    CHECK(LGeneratedChildrenLibrary::Gather(High).IsEmpty());
    CHECK(LGeneratedChildrenLibrary::Gather(Low).IsEmpty());
}

TEST_CASE("A 2D scene shows water cut through from the side, and as deep as it is away from its shore from above")
{
    MWaterTest Test;
    const FEntity Settings = Test.World->CreateEntity("Settings");
    Settings.AddComponent<CSceneSettingsComponent>().bFlat = true;
    Settings.EditComponent<CSceneSettingsComponent>().Plane = EScenePlane::Side;
    FWaterRectangle Rectangle;
    Rectangle.Size = FVector2(1000.0f, 1000.0f);
    Rectangle.Depth = 300.0f;
    const FEntity Pool = Test.Add(Rectangle, FVector::Zero());

    // The bed goes from the right to the left, with an island in the middle, and its left shore is lower
    const FEntity Lake = Test.Add(FWaterLake(), FVector(0.0f, 3000.0f, 0.0f),
        {FSplinePoint(FVector(0.0f, 1000.0f, 100.0f)), FSplinePoint(FVector(0.0f, 500.0f, -200.0f)), FSplinePoint(FVector(0.0f, 0.0f, 50.0f)),
            FSplinePoint(FVector(0.0f, -500.0f, -200.0f)), FSplinePoint(FVector(0.0f, -1000.0f, 0.0f))});
    Test.Step();
    CHECK(LGeneratedChildrenLibrary::Gather(Pool).IsEmpty());
    CHECK(Test.Waters->GetDepth(FVector(0.0f, 100.0f, -250.0f)) == doctest::Approx(250.0f));
    CHECK_FALSE(Test.Waters->FindSurface(FVector(0.0f, 100.0f, -350.0f)).IsSet());
    CHECK(Test.Waters->FindSurface(FVector(0.0f, 100.0f, 50.0f)).GetValue().Depth == 0.0f);
    CHECK(Test.Waters->GetDepth(FVector(0.0f, 2500.0f, -150.0f)) == doctest::Approx(150.0f));
    CHECK(Test.Waters->GetDepth(FVector(0.0f, 3000.0f, -20.0f)) == 0.0f);

    // From above, every triangle of a round lake is as deep as its place, also in the middle, where no corner of the shore is
    Settings.EditComponent<CSceneSettingsComponent>().Plane = EScenePlane::TopDown;
    TArray<FSplinePoint> Shore;
    for (int32 Corner = 0; Corner < 12; ++Corner)
    {
        const float Angle = static_cast<float>(Corner) / 12.0f * 2.0f * LMathLibrary::Pi;
        Shore.Add(FSplinePoint(FVector(LMathLibrary::Cos(Angle), LMathLibrary::Sin(Angle), 0.0f) * 600.0f));
    }
    Lake.EditComponent<CSplineComponent>().Points = Shore;
    Lake.EditComponent<CSplineComponent>().bClosed = true;
    Test.Step();
    CHECK(Test.Waters->GetDepth(FVector(0.0f, 3500.0f, 0.0f)) == doctest::Approx(100.0f).epsilon(0.05));
    FSceneView View;
    Test.Waters->AddToView(*Test.World, View);
    REQUIRE(View.Waters.Num() == 2);
    for (const FRenderFlatWater& Water : View.Waters)
    {
        float Area = 0.0f;
        float Wrong = 0.0f;
        for (int32 First = 0; First < Water.Mesh->Indices.Num(); First += 3)
        {
            const FFlatWaterCorner& A = Water.Mesh->Corners[Water.Mesh->Indices[First]];
            const FFlatWaterCorner& B = Water.Mesh->Corners[Water.Mesh->Indices[First + 1]];
            const FFlatWaterCorner& C = Water.Mesh->Corners[Water.Mesh->Indices[First + 2]];
            const FVector Middle = Water.Place.TransformPosition((A.Place + B.Place + C.Place) / 3.0f);
            Area += FVector::CrossProduct(B.Place - A.Place, C.Place - A.Place).Length() * 0.5f;
            Wrong = LMathLibrary::Max(Wrong, LMathLibrary::Abs((A.Depth + B.Depth + C.Depth) / 3.0f - Test.Waters->GetDepth(Middle)));
        }
        CHECK(Area == doctest::Approx(Water.Entity == Pool ? 1000000.0f : LMathLibrary::Pi * 360000.0f).epsilon(0.02));
        CHECK(Wrong < 15.0f);
    }
}
