#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Water/Components/CWaterComponent.h"
#include "Water/Subsystems/SWaterSubsystem.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Libraries/LGeneratedChildrenLibrary.h"
#include "World/Objects/MSession.h"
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
