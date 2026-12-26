#include "SubsystemTypeTestTypes.h"
#include "World/Components/CGeneratedComponent.h"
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

public: // Variables
    /** The registry */
    MComponentRegistry Types;
};
