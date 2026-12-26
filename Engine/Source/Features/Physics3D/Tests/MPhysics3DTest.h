#pragma once

#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Modules/Types/FTestRegistries.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Libraries/LPhysics3DDebugLibrary.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "Physics3D/Types/FBody3DEvents.h"
#include "Physics3D/Types/FPhysics3DSettings.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Debug/Types/FDebugBodies.h"

#include <doctest/doctest.h>

// A world with 3D physics, stepped at 60 steps a second, as the application steps a game
class MPhysics3DTest final
{
public: // Functions
    /** A world with physics, and World Settings with Gravity */
    explicit MPhysics3DTest(FVector Gravity = {}, MJobSystem* Jobs = nullptr)
        : Registry(MAssetRegistry::Create("Physics3DTests-NoContent", FTestRegistries::GetLinked().GetRegistry<MAssetTypeRegistry>()).StealValue()),
          Loader(MakeUnique<MAssetLoader>(*Registry, nullptr)),
          World(MakeWorld(Session, Jobs, *Loader)),
          Physics(World->AddSubsystem<SPhysics3DSubsystem>(ETickGroup::Physics))
    {
        const FEntity Settings = World->CreateEntity("World Settings");
        Settings.AddComponent<CSceneSettingsComponent>();
        Settings.AddComponent<FPhysics3DSettings>().Gravity = Gravity;
    }

    /** An entity at Location, in centimeters */
    [[nodiscard]] FEntity Make(FStringView Name, FVector Location) const
    {
        const FEntity Entity = World->CreateEntity(Name);
        Entity.AddComponent<CTransformComponent>();
        Entity.EditComponent<CTransformComponent>().Local.Location = Location;
        return Entity;
    }

    /** A static box of Size whose top is at Height, around the origin */
    FEntity MakeGround(float Height = 0.0f, FVector Size = FVector(10000.0f, 10000.0f, 100.0f)) const
    {
        const FEntity Ground = Make("Ground", FVector(0.0f, 0.0f, Height - Size.Z * 0.5f));
        Ground.AddComponent(MakeBoxCollider(Size));
        return Ground;
    }

    /** A box collider of Size, in centimeters */
    [[nodiscard]] static CCollider3DComponent MakeBoxCollider(const FVector& Size)
    {
        CCollider3DComponent Collider;
        Collider.Shape = ECollider3DShape::Box;
        Collider.Size = Size;
        return Collider;
    }

    /** A capsule collider of Radius, standing Height tall from end to end, in centimeters */
    [[nodiscard]] static CCollider3DComponent MakeCapsuleCollider(float Radius, float Height)
    {
        CCollider3DComponent Collider;
        Collider.Shape = ECollider3DShape::Capsule;
        Collider.Radius = Radius;
        Collider.Height = Height;
        return Collider;
    }

    /** A collider of the collision of Mesh */
    [[nodiscard]] static CCollider3DComponent MakeMeshCollider(FAssetId Mesh)
    {
        CCollider3DComponent Collider;
        Collider.Shape = ECollider3DShape::Mesh;
        Collider.Mesh = Mesh;
        return Collider;
    }

    /** A height field from HeightMap, Size across, black to white over HeightRange in cm */
    [[nodiscard]] static CCollider3DComponent MakeFieldCollider(FAssetId HeightMap, FVector2 Size, FVector2 HeightRange)
    {
        CCollider3DComponent Collider;
        Collider.Shape = ECollider3DShape::HeightField;
        Collider.Size = FVector(Size.X, Size.Y, 0.0f);
        Collider.HeightMap = HeightMap;
        Collider.HeightRange = HeightRange;
        return Collider;
    }

    /** A ball of Radius, in centimeters, that only notices what is inside it */
    [[nodiscard]] static CCollider3DComponent MakeSensorCollider(float Radius)
    {
        CCollider3DComponent Collider;
        Collider.Radius = Radius;
        Collider.bSensor = true;
        return Collider;
    }

    /** A world whose session holds Loader, and Jobs when not null */
    [[nodiscard]] static TUniquePtr<MWorld> MakeWorld(MSession& Session, MJobSystem* Jobs, MAssetLoader& Loader)
    {
        Session.Seed(Loader);
        if (Jobs != nullptr)
        {
            Session.Seed(*Jobs);
        }
        return MWorld::Create(nullptr, EWorldType::Game, &Session);
    }

    /** Takes Steps fixed steps */
    void Step(int32 Steps = 1) const
    {
        for (int32 Index = 0; Index < Steps; ++Index)
        {
            World->FixedUpdate(1.0f / 60.0f);
        }
    }

    /** True when the body of Entity sleeps */
    [[nodiscard]] bool IsAsleep(FEntity Entity) const
    {
        FDebugBodies Found;
        Physics.AddDebugBodies(Found);
        return Found.Bodies.ContainsByPredicate([Entity](const FDebugBody& Body)
        {
            return Body.Entity == Entity && !Body.bAwake;
        });
    }

    /** Where Entity is in the world, in centimeters */
    [[nodiscard]] static FVector GetLocation(FEntity Entity) { return Entity.ComputeWorldTransform().Location; }

    /** A mesh whose triangles use each of Points, so its hull is the hull of Points */
    [[nodiscard]] static FMeshData MakeMesh(TArrayView<const FVector> Points)
    {
        FMeshData Mesh;
        for (const FVector& Point : Points)
        {
            FMeshVertex Vertex;
            Vertex.Position = Point;
            Mesh.Vertices.Add(Vertex);
        }
        for (int32 Index = 0; Index < Points.Num(); ++Index)
        {
            Mesh.Indices.Add(static_cast<uint32>(Index));
            Mesh.Indices.Add(static_cast<uint32>((Index + 1) % Points.Num()));
            Mesh.Indices.Add(static_cast<uint32>((Index + 2) % Points.Num()));
        }
        AddSection(Mesh);
        return Mesh;
    }

    /** Adds to Mesh a section of all its indices */
    static void AddSection(FMeshData& Mesh)
    {
        FMeshSection Section;
        Section.IndexCount = static_cast<uint32>(Mesh.Indices.Num());
        Mesh.Sections.Add(Section);
    }

    /** Adds to Mesh a node named Name at Location under Parent, or at the top for -1 */
    static void AddNode(FMeshData& Mesh, FStringView Name, const FVector& Location, int32 Parent = -1)
    {
        FMeshNode Node;
        Node.Name = FString(Name);
        Node.Parent = Parent;
        Node.Transform.Location = Location;
        Mesh.Nodes.Add(MoveTemp(Node));
    }

    /** Adds to Mesh a collision piece of Shape around Points, placed by node Node */
    static void AddPiece(FMeshData& Mesh, EMeshCollisionShape Shape, TArray<FVector> Points, int32 Node = -1)
    {
        FMeshCollision Piece;
        Piece.Shape = Shape;
        Piece.Node = Node;
        Piece.Points = MoveTemp(Points);
        Mesh.Collision.Add(MoveTemp(Piece));
    }

    /** The eight corners of a cube of Half on each side of the origin */
    [[nodiscard]] static TArray<FVector> MakeCorners(float Half)
    {
        TArray<FVector> Corners;
        for (int32 Corner = 0; Corner < 8; ++Corner)
        {
            Corners.Add(FVector(Half, Half, Half).GetBoxCorner(Corner));
        }
        return Corners;
    }

    /** Points on a ball of Radius in rings about Z; HalfLength turns it into a capsule */
    [[nodiscard]] static TArray<FVector> MakeBall(float Radius, float HalfLength, int32 Rings = 16, int32 Steps = 32)
    {
        TArray<FVector> Points;
        for (int32 Ring = 1; Ring < Rings; ++Ring)
        {
            const float Polar = LMathLibrary::Pi * static_cast<float>(Ring) / static_cast<float>(Rings);
            for (int32 Step = 0; Step < Steps; ++Step)
            {
                const float Around = 2.0f * LMathLibrary::Pi * static_cast<float>(Step) / static_cast<float>(Steps);
                const FVector Point = FVector(LMathLibrary::Sin(Polar) * LMathLibrary::Cos(Around),
                                          LMathLibrary::Sin(Polar) * LMathLibrary::Sin(Around), LMathLibrary::Cos(Polar))
                    * Radius;
                const float Apart = Point.X > 0.001f ? HalfLength : (Point.X < -0.001f ? -HalfLength : 0.0f);
                Points.Add(Point + FVector(Apart, 0.0f, 0.0f));
            }
        }
        Points.Add(FVector(0.0f, 0.0f, Radius));
        Points.Add(FVector(0.0f, 0.0f, -Radius));
        return Points;
    }

    /** A mesh of closed cubes of Half on each side of each of Centers, their triangles facing out */
    [[nodiscard]] static FMeshData MakeBoxes(const TArray<FVector>& Centers, float Half)
    {
        static constexpr uint32 Faces[] = {
            0, 3, 2, 0, 1, 3, 4, 7, 5, 4, 6, 7, 0, 5, 1, 0, 4, 5, 2, 7, 6, 2, 3, 7, 0, 6, 4, 0, 2, 6, 1, 7, 3, 1, 5, 7};
        FMeshData Mesh;
        for (const FVector& Center : Centers)
        {
            const uint32 First = static_cast<uint32>(Mesh.Vertices.Num());
            for (const FVector& Corner : MakeCorners(Half))
            {
                FMeshVertex Vertex;
                Vertex.Position = Center + Corner;
                Mesh.Vertices.Add(Vertex);
            }
            for (const uint32 Index : Faces)
            {
                Mesh.Indices.Add(First + Index);
            }
        }
        AddSection(Mesh);
        return Mesh;
    }

    /** Averages the milliseconds per step spent in trace zone Zone; 0 when tracing is off */
    [[nodiscard]] double MeasureZone(FStringView Zone, int32 Steps) const
    {
        // The frame open now holds the zones of earlier steps: it is closed, then dropped
        LTraceLibrary::BeginFrame();
        LTraceLibrary::Clear();
        for (int32 Index = 0; Index < Steps; ++Index)
        {
            Step();
            LTraceLibrary::BeginFrame();
        }
        double Total = 0.0;
        LTraceLibrary::ReadFrames([Zone, &Total](TArrayView<const FTraceFrame> Frames)
        {
            for (const FTraceFrame& Frame : Frames)
            {
                for (const FTraceTimer& Timer : LTraceLibrary::ComputeTimers(Frame))
                {
                    Total += Timer.Name == Zone ? Timer.InclusiveMilliseconds : 0.0;
                }
            }
        });
        LTraceLibrary::Clear();
        return Total / static_cast<double>(Steps);
    }

public: // Variables
    /** An empty index of assets, for the loader */
    TUniquePtr<MAssetRegistry> Registry;

    /** The meshes and height maps of colliders, which tests add */
    TUniquePtr<MAssetLoader> Loader;

    /** The session the physics finds the loader and the jobs in */
    MSession Session;

    /** The world */
    TUniquePtr<MWorld> World;

    /** Its physics */
    SPhysics3DSubsystem& Physics;
};

// A behavior that counts what goes into its entity's sensor, and what leaves
class BPhysics3DTestGateBehavior final : public BBehavior
{
public: // Functions
    void OnSetup() override
    {
        FBody3DEvents& Events = GetEntity().FindOrAddComponent<FBody3DEvents>();
        Events.OnTouchBegin.Add(this, &BPhysics3DTestGateBehavior::OnEntered);
        Events.OnTouchEnd.Add(this, &BPhysics3DTestGateBehavior::OnLeft);
    }

    /** Counts a body that went in, and keeps it with the way from the sensor to it */
    void OnEntered(const FTouch3D& Touch)
    {
        ++Entered;
        Visitor = Touch.Other;
        Normal = Touch.Normal;
    }

    /** Counts Other leaving, when it is the last body that went in */
    void OnLeft(FEntity Other) { Left += Other == Visitor ? 1 : 0; }

public: // Variables
    /** How many times a body went in */
    int32 Entered = 0;

    /** How many times the last visitor left */
    int32 Left = 0;

    /** The last body that went in */
    FEntity Visitor;

    /** The direction from the sensor to the last visitor */
    FVector Normal;
};
