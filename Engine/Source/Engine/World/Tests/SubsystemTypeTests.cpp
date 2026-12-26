#include "SubsystemTypeTestTypes.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

#include <doctest/doctest.h>

// A subsystem that writes its name into the shared log each fixed step and each editor frame
class SLoggingSubsystem : public SSubsystem
{
public: // Functions
    /** A subsystem that writes Name into the log */
    explicit SLoggingSubsystem(FStringView InName)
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
class SEveryWorldTestSubsystem final : public SLoggingSubsystem
{
public: // Functions
    SEveryWorldTestSubsystem()
        : SLoggingSubsystem("Every")
    {
    }
};

// A subsystem used with CUsedTestComponent, also in the editor
class SUsedTestSubsystem final : public SLoggingSubsystem
{
public: // Functions
    SUsedTestSubsystem()
        : SLoggingSubsystem("Used")
    {
    }
};

// A subsystem used with COtherUsedTestComponent, registered first
class SOtherUsedTestSubsystem final : public SLoggingSubsystem
{
public: // Functions
    SOtherUsedTestSubsystem()
        : SLoggingSubsystem("Other")
    {
    }
};

// A subsystem that no registry knows
class SUnregisteredTestSubsystem final : public SLoggingSubsystem
{
public: // Functions
    SUnregisteredTestSubsystem()
        : SLoggingSubsystem("Added")
    {
    }
};

// A subsystem that adds a used component to a new entity in its first fixed step
class SSpawningTestSubsystem final : public SSubsystem
{
public: // Functions
    void OnFixedUpdate(MWorld& World, float) override
    {
        if (!bSpawned)
        {
            bSpawned = true;
            World.CreateEntity("Spawned").AddComponent<CUsedTestComponent>();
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
        Types.Register<CUsedTestComponent>();
        Types.Register<COtherUsedTestComponent>();

        FSubsystemType OtherUsed;
        OtherUsed.Group = ETickGroup::PrePhysics;
        OtherUsed.UsedWith = {&LReflectionLibrary::GetStruct<COtherUsedTestComponent>()};
        Types.RegisterSubsystem<SOtherUsedTestSubsystem>(MoveTemp(OtherUsed));

        FSubsystemType Used;
        Used.Group = ETickGroup::PrePhysics;
        Used.UsedWith = {&LReflectionLibrary::GetStruct<CUsedTestComponent>()};
        Used.bInEditor = true;
        Types.RegisterSubsystem<SUsedTestSubsystem>(MoveTemp(Used));

        FSubsystemType EveryWorld;
        EveryWorld.Group = ETickGroup::PrePhysics;
        Types.RegisterSubsystem<SEveryWorldTestSubsystem>(MoveTemp(EveryWorld));
    }

public: // Variables
    /** What the subsystems wrote, empty at first */
    TArray<FString>& Log = SLoggingSubsystem::Log;

    /** The registry */
    MComponentRegistry Types;
};

TEST_CASE("A world made with types makes every-world subsystems at once and the others with their first component")
{
    MSubsystemTestTypes Test;
    TUniquePtr<MWorld> World = MWorld::Create(&Test.Types);
    CHECK(World->FindSubsystem<SEveryWorldTestSubsystem>() != nullptr);
    CHECK(World->FindSubsystem<SUsedTestSubsystem>() == nullptr);

    const FEntity Entity = World->CreateEntity("Entity");
    Entity.AddComponent<CUsedTestComponent>();
    SUsedTestSubsystem* const Used = World->FindSubsystem<SUsedTestSubsystem>();
    REQUIRE(Used != nullptr);
    CHECK(World->FindSubsystem<SOtherUsedTestSubsystem>() == nullptr);

    // A second component makes nothing new, and a world without types makes nothing
    World->CreateEntity("Second").AddComponent<CUsedTestComponent>();
    CHECK(World->FindSubsystem<SUsedTestSubsystem>() == Used);
    TUniquePtr<MWorld> Plain = MWorld::Create();
    Plain->CreateEntity("Entity").AddComponent<CUsedTestComponent>();
    CHECK(Plain->FindSubsystem<SUsedTestSubsystem>() == nullptr);
}

TEST_CASE("Registered subsystems run in registration order, whatever order their components came in, before added ones")
{
    MSubsystemTestTypes Test;
    TUniquePtr<MWorld> World = MWorld::Create(&Test.Types);
    World->AddSubsystem<SUnregisteredTestSubsystem>(ETickGroup::PrePhysics);
    World->CreateEntity("Used").AddComponent<CUsedTestComponent>();
    World->CreateEntity("Other").AddComponent<COtherUsedTestComponent>();
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Test.Log == TArray<FString>{"Other", "Used", "Every", "Added"});
}

TEST_CASE("A registered subsystem made in the middle of a step starts in time for its group in that step")
{
    MComponentRegistry Types;
    Types.Register<CUsedTestComponent>();
    TArray<FString>& Log = SLoggingSubsystem::Log;
    Log.Clear();
    FSubsystemType Used;
    Used.Group = ETickGroup::Physics;
    Used.UsedWith = {&LReflectionLibrary::GetStruct<CUsedTestComponent>()};
    Types.RegisterSubsystem<SUsedTestSubsystem>(MoveTemp(Used));
    TUniquePtr<MWorld> World = MWorld::Create(&Types);
    World->AddSubsystem<SSpawningTestSubsystem>(ETickGroup::PrePhysics);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Log == TArray<FString>{"Used"});
}

TEST_CASE("A world finds what its session holds, also a service that is no subsystem, and an Edit world does not")
{
    struct FPlainService final
    {
    };
    FPlainService Service;
    MSession Session;
    Session.Seed(Service);
    CHECK(MWorld::Create(nullptr, EWorldType::Game, &Session)->FindSubsystem<FPlainService>() == &Service);
    CHECK(MWorld::Create(nullptr, EWorldType::Edit, &Session)->FindSubsystem<FPlainService>() == nullptr);
    CHECK(MWorld::Create()->FindSubsystem<FPlainService>() == nullptr);
}

TEST_CASE("An Edit world makes only the subsystems made for the editor, and runs them between edits")
{
    MSubsystemTestTypes Test;
    TUniquePtr<MWorld> World = MWorld::Create(&Test.Types, EWorldType::Edit);
    CHECK(World->GetType() == EWorldType::Edit);
    CHECK(World->FindSubsystem<SEveryWorldTestSubsystem>() == nullptr);
    World->CreateEntity("Other").AddComponent<COtherUsedTestComponent>();
    World->CreateEntity("Used").AddComponent<CUsedTestComponent>();
    CHECK(World->FindSubsystem<SOtherUsedTestSubsystem>() == nullptr);
    REQUIRE(World->FindSubsystem<SUsedTestSubsystem>() != nullptr);
    World->EditUpdate(1.0f / 60.0f);
    CHECK(Test.Log == TArray<FString>{"Used edit"});
}

// Makes the generated children of every changed generator between edits, as a terrain does
class SGeneratorTestSubsystem final : public SSubsystem
{
public: // Functions
    void OnEditUpdate(MWorld& World, float) override
    {
        if (Changes == IndexNone)
        {
            Changes = World.WatchChanges<CGeneratorTestComponent>();
        }
        for (const FEntity Source : World.TakeChanges(Changes))
        {
            if (!Source.IsValid() || !Source.HasComponent<CGeneratorTestComponent>())
            {
                continue;
            }
            for (const FEntity Child : Source.GetChildren())
            {
                if (Child.HasComponent<CGeneratedComponent>())
                {
                    Child.Destroy();
                }
            }
            for (int32 Index = 0; Index < Source.GetComponent<CGeneratorTestComponent>().Count; ++Index)
            {
                const FEntity Child = World.CreateEntity("Generated");
                Child.AddComponent<CGeneratedComponent>();
                Child.SetParent(Source);
            }
        }
    }

private: // Variables
    /** The list of changed generators */
    int32 Changes = IndexNone;
};

// A registry with the generator and its subsystem
class MGeneratorTestTypes final
{
public: // Functions
    /** Registers the generator and its subsystem, for editors too */
    MGeneratorTestTypes()
    {
        Types.Register<CGeneratorTestComponent>();
        FSubsystemType Generator;
        Generator.Group = ETickGroup::PostPhysics;
        Generator.UsedWith = {&LReflectionLibrary::GetStruct<CGeneratorTestComponent>()};
        Generator.bInEditor = true;
        Types.RegisterSubsystem<SGeneratorTestSubsystem>(MoveTemp(Generator));
    }

    /** How many generated children Source has */
    [[nodiscard]] static int32 CountGenerated(FEntity Source)
    {
        int32 Count = 0;
        for (const FEntity Child : Source.GetChildren())
        {
            Count += Child.HasComponent<CGeneratedComponent>() ? 1 : 0;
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
    const FEntity Source = World->CreateEntity("Source");
    Source.AddComponent<CTransformComponent>();
    Source.AddComponent<CGeneratorTestComponent>();
    BCountingTestBehavior& Behavior = Source.AddBehavior<BCountingTestBehavior>();
    World->EditUpdate(1.0f / 60.0f);
    CHECK(MGeneratorTestTypes::CountGenerated(Source) == 2);

    // Nothing changed: the same children stay
    const TArray<FEntity> Before = Source.GetChildren();
    World->EditUpdate(1.0f / 60.0f);
    CHECK(Source.GetChildren() == Before);

    // An edit makes them again, as many as it says
    Source.EditComponent<CGeneratorTestComponent>().Count = 5;
    World->EditUpdate(1.0f / 60.0f);
    CHECK(MGeneratorTestTypes::CountGenerated(Source) == 5);
    for (const FEntity Old : Before)
    {
        CHECK_FALSE(Old.IsValid());
    }

    // Behaviors do not run in an editor, and destroying the source takes its children along
    CHECK(Behavior.Calls == 0);
    const TArray<FEntity> Children = Source.GetChildren();
    World->DestroyEntity(Source);
    for (const FEntity Child : Children)
    {
        CHECK_FALSE(Child.IsValid());
    }
}
