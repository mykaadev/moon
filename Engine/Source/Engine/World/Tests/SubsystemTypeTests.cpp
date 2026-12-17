#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "World/MBehavior.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// A component that a registered test subsystem is used with
struct FUsedTestComponent final
{
    /** A number, so reflection describes the type */
    MPROPERTY(EditAnywhere)
    int32 Value = 0;
};

// A second component, with a subsystem registered before the first's
struct FOtherUsedTestComponent final
{
    /** A number, so reflection describes the type */
    MPROPERTY(EditAnywhere)
    int32 Value = 0;
};

// A subsystem that writes its name into the shared log each fixed step and each editor frame
class MLoggingSubsystem : public MSubsystem
{
public: // Functions
    /** A subsystem that writes Name into the log */
    explicit MLoggingSubsystem(FStringView InName)
        : Name(InName)
    {
    }

    void OnFixedUpdate(MWorld&, float) override { Log.Add(Name); }

    void OnEditUpdate(MWorld&, float) override { Log.Add(FString::Format("{} edit", Name)); }

public: // Variables
    /** Where every logging subsystem writes, emptied by each test */
    inline static TArray<FString> Log;

private: // Variables
    /** Its name in the log */
    FString Name;
};

// A subsystem that every world runs
class MEveryWorldTestSubsystem final : public MLoggingSubsystem
{
public: // Functions
    MEveryWorldTestSubsystem()
        : MLoggingSubsystem("Every")
    {
    }
};

// A subsystem used with FUsedTestComponent, also in the editor
class MUsedTestSubsystem final : public MLoggingSubsystem
{
public: // Functions
    MUsedTestSubsystem()
        : MLoggingSubsystem("Used")
    {
    }
};

// A subsystem used with FOtherUsedTestComponent, registered first
class MOtherUsedTestSubsystem final : public MLoggingSubsystem
{
public: // Functions
    MOtherUsedTestSubsystem()
        : MLoggingSubsystem("Other")
    {
    }
};

// A subsystem that no registry knows
class MUnregisteredTestSubsystem final : public MLoggingSubsystem
{
public: // Functions
    MUnregisteredTestSubsystem()
        : MLoggingSubsystem("Added")
    {
    }
};

// A subsystem that adds a used component to a new entity in its first fixed step
class MSpawningTestSubsystem final : public MSubsystem
{
public: // Functions
    void OnFixedUpdate(MWorld& World, float) override
    {
        if (!bSpawned)
        {
            bSpawned = true;
            World.CreateEntity("Spawned").AddComponent<FUsedTestComponent>();
        }
    }

private: // Variables
    /** True once it added its entity */
    bool bSpawned = false;
};

// A registry with the test components and their subsystems, writing into one log
class MSubsystemTestTypes final
{
public: // Functions
    /** Registers the components, then the subsystems: the other one first, so it runs first */
    MSubsystemTestTypes()
    {
        Log.Clear();
        Types.Register<FUsedTestComponent>();
        Types.Register<FOtherUsedTestComponent>();

        FSubsystemType OtherUsed;
        OtherUsed.Group = ETickGroup::PrePhysics;
        OtherUsed.UsedWith = {&FReflection::GetStruct<FOtherUsedTestComponent>()};
        Types.RegisterSubsystem<MOtherUsedTestSubsystem>(MoveTemp(OtherUsed));

        FSubsystemType Used;
        Used.Group = ETickGroup::PrePhysics;
        Used.UsedWith = {&FReflection::GetStruct<FUsedTestComponent>()};
        Used.bInEditor = true;
        Types.RegisterSubsystem<MUsedTestSubsystem>(MoveTemp(Used));

        FSubsystemType EveryWorld;
        EveryWorld.Group = ETickGroup::PrePhysics;
        Types.RegisterSubsystem<MEveryWorldTestSubsystem>(MoveTemp(EveryWorld));
    }

public: // Variables
    /** What the subsystems wrote, empty at first */
    TArray<FString>& Log = MLoggingSubsystem::Log;

    /** The registry */
    MComponentRegistry Types;
};

TEST_CASE("A world made with types makes every-world subsystems at once and the others with their first component")
{
    MSubsystemTestTypes Test;
    TUniquePtr<MWorld> World = MWorld::Create(&Test.Types);
    CHECK(World->FindSubsystem<MEveryWorldTestSubsystem>() != nullptr);
    CHECK(World->FindSubsystem<MUsedTestSubsystem>() == nullptr);

    const MEntity Entity = World->CreateEntity("Entity");
    Entity.AddComponent<FUsedTestComponent>();
    MUsedTestSubsystem* const Used = World->FindSubsystem<MUsedTestSubsystem>();
    REQUIRE(Used != nullptr);
    CHECK(World->FindSubsystem<MOtherUsedTestSubsystem>() == nullptr);

    // A second component makes nothing new, and a world without types makes nothing
    World->CreateEntity("Second").AddComponent<FUsedTestComponent>();
    CHECK(World->FindSubsystem<MUsedTestSubsystem>() == Used);
    TUniquePtr<MWorld> Plain = MWorld::Create();
    Plain->CreateEntity("Entity").AddComponent<FUsedTestComponent>();
    CHECK(Plain->FindSubsystem<MUsedTestSubsystem>() == nullptr);
}

TEST_CASE("Registered subsystems run in registration order, whatever order their components came in, before added ones")
{
    MSubsystemTestTypes Test;
    TUniquePtr<MWorld> World = MWorld::Create(&Test.Types);
    World->AddSubsystem<MUnregisteredTestSubsystem>(ETickGroup::PrePhysics);
    World->CreateEntity("Used").AddComponent<FUsedTestComponent>();
    World->CreateEntity("Other").AddComponent<FOtherUsedTestComponent>();
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Test.Log == TArray<FString>{"Other", "Used", "Every", "Added"});
}

TEST_CASE("A registered subsystem made in the middle of a step starts in time for its group in that step")
{
    MComponentRegistry Types;
    Types.Register<FUsedTestComponent>();
    TArray<FString>& Log = MLoggingSubsystem::Log;
    Log.Clear();
    FSubsystemType Used;
    Used.Group = ETickGroup::Physics;
    Used.UsedWith = {&FReflection::GetStruct<FUsedTestComponent>()};
    Types.RegisterSubsystem<MUsedTestSubsystem>(MoveTemp(Used));
    TUniquePtr<MWorld> World = MWorld::Create(&Types);
    World->AddSubsystem<MSpawningTestSubsystem>(ETickGroup::PrePhysics);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Log == TArray<FString>{"Used"});
}

TEST_CASE("An Edit world makes only the subsystems made for the editor, and runs them between edits")
{
    MSubsystemTestTypes Test;
    TUniquePtr<MWorld> World = MWorld::Create(&Test.Types, EWorldType::Edit);
    CHECK(World->GetType() == EWorldType::Edit);
    CHECK(World->FindSubsystem<MEveryWorldTestSubsystem>() == nullptr);
    World->CreateEntity("Other").AddComponent<FOtherUsedTestComponent>();
    World->CreateEntity("Used").AddComponent<FUsedTestComponent>();
    CHECK(World->FindSubsystem<MOtherUsedTestSubsystem>() == nullptr);
    REQUIRE(World->FindSubsystem<MUsedTestSubsystem>() != nullptr);
    World->EditUpdate(1.0f / 60.0f);
    CHECK(Test.Log == TArray<FString>{"Used edit"});
}

// A component whose entity gets Count generated children
struct FGeneratorTestComponent final
{
    /** How many children it gets */
    MPROPERTY(EditAnywhere)
    int32 Count = 2;
};

// Makes the generated children of every changed generator between edits, as a terrain does
class MGeneratorTestSubsystem final : public MSubsystem
{
public: // Functions
    void OnEditUpdate(MWorld& World, float) override
    {
        if (Changes == IndexNone)
        {
            Changes = World.WatchChanges<FGeneratorTestComponent>();
        }
        for (const MEntity Source : World.TakeChanges(Changes))
        {
            if (!Source.IsValid() || !Source.HasComponent<FGeneratorTestComponent>())
            {
                continue;
            }
            for (const MEntity Child : Source.GetChildren())
            {
                if (Child.HasComponent<FGeneratedComponent>())
                {
                    Child.Destroy();
                }
            }
            for (int32 Index = 0; Index < Source.GetComponent<FGeneratorTestComponent>().Count; ++Index)
            {
                const MEntity Child = World.CreateEntity("Generated");
                Child.AddComponent<FGeneratedComponent>();
                Child.SetParent(Source);
            }
        }
    }

private: // Variables
    /** The list of changed generators */
    int32 Changes = IndexNone;
};

// A behavior that counts its steps and frames
class MCountingTestBehavior final : public MBehavior
{
public: // Functions
    void OnFixedUpdate(float) override { ++Calls; }
    void OnUpdate(float) override { ++Calls; }

public: // Variables
    /** How many times it ran */
    int32 Calls = 0;
};

// A registry with the generator and its subsystem
class MGeneratorTestTypes final
{
public: // Functions
    /** Registers the generator and its subsystem, for editors too */
    MGeneratorTestTypes()
    {
        Types.Register<FGeneratorTestComponent>();
        FSubsystemType Generator;
        Generator.Group = ETickGroup::PostPhysics;
        Generator.UsedWith = {&FReflection::GetStruct<FGeneratorTestComponent>()};
        Generator.bInEditor = true;
        Types.RegisterSubsystem<MGeneratorTestSubsystem>(MoveTemp(Generator));
    }

    /** How many generated children Source has */
    [[nodiscard]] static int32 CountGenerated(MEntity Source)
    {
        int32 Count = 0;
        for (const MEntity Child : Source.GetChildren())
        {
            Count += Child.HasComponent<FGeneratedComponent>() ? 1 : 0;
        }
        return Count;
    }

public: // Variables
    /** The registry */
    MComponentRegistry Types;
};

TEST_CASE("An Edit world's subsystem makes generated children between edits, and makes them again when their source changes")
{
    MGeneratorTestTypes Test;
    TUniquePtr<MWorld> World = MWorld::Create(&Test.Types, EWorldType::Edit);
    const MEntity Source = World->CreateEntity("Source");
    Source.AddComponent<FTransformComponent>();
    Source.AddComponent<FGeneratorTestComponent>();
    MCountingTestBehavior& Behavior = Source.AddBehavior<MCountingTestBehavior>();
    World->EditUpdate(1.0f / 60.0f);
    CHECK(MGeneratorTestTypes::CountGenerated(Source) == 2);

    // Nothing changed: the same children stay
    const TArray<MEntity> Before = Source.GetChildren();
    World->EditUpdate(1.0f / 60.0f);
    CHECK(Source.GetChildren() == Before);

    // An edit makes them again, as many as it says
    Source.EditComponent<FGeneratorTestComponent>().Count = 5;
    World->EditUpdate(1.0f / 60.0f);
    CHECK(MGeneratorTestTypes::CountGenerated(Source) == 5);
    for (const MEntity Old : Before)
    {
        CHECK_FALSE(Old.IsValid());
    }

    // Behaviors do not run in an editor, and destroying the source takes its children along
    CHECK(Behavior.Calls == 0);
    const TArray<MEntity> Children = Source.GetChildren();
    World->DestroyEntity(Source);
    for (const MEntity Child : Children)
    {
        CHECK_FALSE(Child.IsValid());
    }
}
