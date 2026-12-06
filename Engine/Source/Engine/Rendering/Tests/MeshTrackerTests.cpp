#include "Components/Data/Components.h"
#include "Meshes/MeshesTypes.h"
#include "Rendering/MMeshTracker.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// Builds the worlds the mesh tracker tests follow
class FMeshTrackerTestLibrary final
{
public:
    FMeshTrackerTestLibrary() = delete;

    /** A new entity Name with a transform and a mesh, under Parent when it is valid */
    static MEntity AddMesh(MWorld& World, FStringView Name, MEntity Parent = {})
    {
        const MEntity Entity = World.CreateEntity(Name);
        Entity.Add<FTransformComponent>();
        Entity.Add<FStaticMeshComponent>({.Mesh = FAssetId::New()});
        if (Parent.IsValid())
        {
            Entity.SetParent(Parent);
        }
        return Entity;
    }

    /** Takes one step of World */
    static void Step(MWorld& World)
    {
        World.FixedUpdate(1.0f / 60.0f);
    }
};

// A tracker and what its last gather sent
struct FMeshTrackerTestRun final
{
    /** The tracker */
    MMeshTracker Tracker;

    /** The meshes the last gather sent */
    TArray<FRenderMesh> Sets;

    /** The slots the last gather emptied */
    TArray<int32> Removed;

    /** Gathers World's changes, and Overlay's when it is set, at Alpha; true when everything was sent again */
    bool Gather(MWorld& World, float Alpha = 1.0f, MWorld* Overlay = nullptr)
    {
        Sets.Clear();
        Removed.Clear();
        return Tracker.Gather(World, Alpha, Sets, Removed, Overlay);
    }
};

TEST_CASE("A still mesh is sent once, then once more where it settles, then never again")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Crate = FMeshTrackerTestLibrary::AddMesh(*World, "Crate");
    FMeshTrackerTestLibrary::Step(*World);
    FMeshTrackerTestRun Run;
    CHECK(Run.Gather(*World));
    REQUIRE(Run.Sets.Num() == 1);
    CHECK(Run.Sets[0].Id == Crate.GetNumber());
    CHECK(Run.Sets[0].Slot == 0);

    FMeshTrackerTestLibrary::Step(*World);
    CHECK_FALSE(Run.Gather(*World));
    REQUIRE(Run.Sets.Num() == 1);
    CHECK_FALSE(Run.Sets[0].bMoved);
    for (int32 Frame = 0; Frame < 3; ++Frame)
    {
        FMeshTrackerTestLibrary::Step(*World);
        CHECK_FALSE(Run.Gather(*World));
        CHECK(Run.Sets.IsEmpty());
        CHECK(Run.Removed.IsEmpty());
    }
}

TEST_CASE("A moving mesh is sent every frame, placed between its steps, and once more when it stops")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Rover = FMeshTrackerTestLibrary::AddMesh(*World, "Rover");
    (void)FMeshTrackerTestLibrary::AddMesh(*World, "Rock");
    FMeshTrackerTestLibrary::Step(*World);
    FMeshTrackerTestLibrary::Step(*World);
    FMeshTrackerTestRun Run;
    (void)Run.Gather(*World);

    Rover.Edit<FTransformComponent>().Local.Location = {100.0f, 0.0f, 0.0f};
    FMeshTrackerTestLibrary::Step(*World);
    for (const float Alpha : {0.25f, 0.75f})
    {
        CHECK_FALSE(Run.Gather(*World, Alpha));
        REQUIRE(Run.Sets.Num() == 1);
        CHECK(Run.Sets[0].Id == Rover.GetNumber());
        CHECK(Run.Sets[0].bMoved);
        CHECK(Run.Sets[0].Transform.Location.X == doctest::Approx(100.0f * Alpha));
    }

    FMeshTrackerTestLibrary::Step(*World);
    (void)Run.Gather(*World, 0.5f);
    REQUIRE(Run.Sets.Num() == 1);
    CHECK_FALSE(Run.Sets[0].bMoved);
    CHECK(Run.Sets[0].Transform.Location.X == 100.0f);
    (void)Run.Gather(*World, 0.5f);
    CHECK(Run.Sets.IsEmpty());
}

TEST_CASE("A hidden or removed mesh empties its slot, which the next new mesh takes at once")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity First = FMeshTrackerTestLibrary::AddMesh(*World, "First");
    const MEntity Second = FMeshTrackerTestLibrary::AddMesh(*World, "Second");
    FMeshTrackerTestLibrary::Step(*World);
    FMeshTrackerTestLibrary::Step(*World);
    FMeshTrackerTestRun Run;
    (void)Run.Gather(*World);
    REQUIRE(Run.Sets.Num() == 2);
    const int32 FirstSlot = Run.Sets[0].Id == First.GetNumber() ? Run.Sets[0].Slot : Run.Sets[1].Slot;

    First.Edit<FStaticMeshComponent>().bVisible = false;
    (void)Run.Gather(*World);
    CHECK(Run.Sets.IsEmpty());
    REQUIRE(Run.Removed.Num() == 1);
    CHECK(Run.Removed[0] == FirstSlot);
    CHECK(Run.Tracker.GetCount() == 1);

    // One gather may empty a slot and fill it again: emptied slots come first
    World->DestroyEntity(Second);
    const MEntity Third = FMeshTrackerTestLibrary::AddMesh(*World, "Third");
    FMeshTrackerTestLibrary::Step(*World);
    (void)Run.Gather(*World);
    REQUIRE(Run.Removed.Num() == 1);
    REQUIRE(Run.Sets.Num() == 1);
    CHECK(Run.Sets[0].Id == Third.GetNumber());
    CHECK(Run.Sets[0].Slot == Run.Removed[0]);

    Run.Tracker.SetEditRules([Third](MEntity Entity) { return Entity == Third; }, false);
    CHECK(Run.Gather(*World));
    CHECK(Run.Sets.IsEmpty());
    CHECK(Run.Tracker.GetCount() == 0);
}

TEST_CASE("A reset, or another world, sends every mesh again")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    (void)FMeshTrackerTestLibrary::AddMesh(*World, "A");
    (void)FMeshTrackerTestLibrary::AddMesh(*World, "B");
    FMeshTrackerTestLibrary::Step(*World);
    FMeshTrackerTestLibrary::Step(*World);
    FMeshTrackerTestRun Run;
    CHECK(Run.Gather(*World));
    CHECK(Run.Sets.Num() == 2);
    CHECK_FALSE(Run.Gather(*World));
    CHECK(Run.Sets.IsEmpty());

    Run.Tracker.Reset();
    CHECK(Run.Gather(*World));
    CHECK(Run.Sets.Num() == 2);

    TUniquePtr<MWorld> Other = MWorld::Create();
    (void)FMeshTrackerTestLibrary::AddMesh(*Other, "C");
    FMeshTrackerTestLibrary::Step(*Other);
    CHECK(Run.Gather(*Other));
    REQUIRE(Run.Sets.Num() == 1);
    CHECK(Run.Sets[0].Slot == 0);
    CHECK(Run.Gather(*World));
    CHECK(Run.Sets.Num() == 2);
}

TEST_CASE("Turning a parent off or on reaches the meshes under it; the editor's rule darkens them instead")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Parent = World->CreateEntity("Parent");
    Parent.Add<FTransformComponent>();
    for (const FStringView Name : {"A", "B", "C"})
    {
        (void)FMeshTrackerTestLibrary::AddMesh(*World, Name, Parent);
    }
    FMeshTrackerTestLibrary::Step(*World);
    FMeshTrackerTestLibrary::Step(*World);
    FMeshTrackerTestRun Run;
    (void)Run.Gather(*World);
    CHECK(Run.Sets.Num() == 3);

    Parent.SetActive(false);
    (void)Run.Gather(*World);
    CHECK(Run.Sets.IsEmpty());
    CHECK(Run.Removed.Num() == 3);

    Parent.SetActive(true);
    (void)Run.Gather(*World);
    CHECK(Run.Sets.Num() == 3);
    CHECK(Run.Removed.IsEmpty());

    Run.Tracker.SetEditRules({}, true);
    Parent.SetActive(false);
    (void)Run.Gather(*World);
    REQUIRE(Run.Sets.Num() == 3);
    for (const FRenderMesh& Mesh : Run.Sets)
    {
        CHECK(Mesh.Tint.R < 255);
        CHECK(Mesh.EmissiveScale == 0.0f);
    }
}

TEST_CASE("An overlay's meshes take slots beside the world's, and leave them when the overlay goes")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    (void)FMeshTrackerTestLibrary::AddMesh(*World, "A");
    FMeshTrackerTestLibrary::Step(*World);
    FMeshTrackerTestLibrary::Step(*World);
    FMeshTrackerTestRun Run;
    (void)Run.Gather(*World);
    REQUIRE(Run.Sets.Num() == 1);
    const int32 WorldSlot = Run.Sets[0].Slot;

    TUniquePtr<MWorld> Preview = MWorld::Create();
    (void)FMeshTrackerTestLibrary::AddMesh(*Preview, "Preview");
    FMeshTrackerTestLibrary::Step(*Preview);
    FMeshTrackerTestLibrary::Step(*Preview);
    CHECK_FALSE(Run.Gather(*World, 1.0f, Preview.Get()));
    REQUIRE(Run.Sets.Num() == 1);
    CHECK(Run.Sets[0].Slot != WorldSlot);
    CHECK(Run.Tracker.GetCount() == 2);
    CHECK_FALSE(Run.Gather(*World, 1.0f, Preview.Get()));
    CHECK(Run.Sets.IsEmpty());

    // Another overlay empties the last one's slots and fills its own
    TUniquePtr<MWorld> Next = MWorld::Create();
    (void)FMeshTrackerTestLibrary::AddMesh(*Next, "Next");
    FMeshTrackerTestLibrary::Step(*Next);
    FMeshTrackerTestLibrary::Step(*Next);
    CHECK_FALSE(Run.Gather(*World, 1.0f, Next.Get()));
    CHECK(Run.Removed.Num() == 1);
    CHECK(Run.Sets.Num() == 1);

    // Without an overlay, only the world's slot is left
    CHECK_FALSE(Run.Gather(*World));
    CHECK(Run.Removed.Num() == 1);
    CHECK(Run.Sets.IsEmpty());
    CHECK(Run.Tracker.GetCount() == 1);
}
