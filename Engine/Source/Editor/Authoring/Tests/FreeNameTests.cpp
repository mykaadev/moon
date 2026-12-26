
#include "World/Components/CNameComponent.h"
#include "MAuthoringTestProject.h"

// Names Entities one after another by the plain rule, which looks through the world for each number
static void NamePlainly(MWorld& World, TArrayView<const FEntity> Entities)
{
    for (const FEntity Entity : Entities)
    {
        const FString Base(Entity.GetName());
        Entity.SetName("Unnamed");
        Entity.SetName(LWorldCommandsLibrary::FindFreeName(Base, ' ', [&World](FStringView Name)
        {
            return World.FindEntity(Name).IsValid();
        }));
    }
}

TEST_CASE("A new entity gets the first number that no name has, counted on from the number of its own name")
{
    const TUniquePtr<MWorld> World = MWorld::Create();
    CHECK(LWorldCommandsLibrary::MakeUniqueName(*World, "Rock") == "Rock");
    CHECK(LWorldCommandsLibrary::MakeUniqueName(*World, "") == "");
    for (const FStringView Name : {"Rock", "Rock", "Rock 2", "Rock 4", "rock 3", "Rock5", "Wall 7", "Wall 8", "12", ""})
    {
        (void)World->CreateEntity(Name);
    }
    CHECK(LWorldCommandsLibrary::MakeUniqueName(*World, "Rock") == "Rock 3");
    CHECK(LWorldCommandsLibrary::MakeUniqueName(*World, "Rock 2") == "Rock 3");
    CHECK(LWorldCommandsLibrary::MakeUniqueName(*World, "Rock 4") == "Rock 5");
    CHECK(LWorldCommandsLibrary::MakeUniqueName(*World, "Rock 9") == "Rock 9");
    CHECK(LWorldCommandsLibrary::MakeUniqueName(*World, "rock") == "rock");

    // Without the space the digits belong to the name, and a name of digits is one name
    CHECK(LWorldCommandsLibrary::MakeUniqueName(*World, "Rock5") == "Rock5 2");
    CHECK(LWorldCommandsLibrary::MakeUniqueName(*World, "Wall 7") == "Wall 9");
    CHECK(LWorldCommandsLibrary::MakeUniqueName(*World, "12") == "12 2");
    CHECK(LWorldCommandsLibrary::MakeUniqueName(*World, "") == " 2");

    // A name that is free again is given again
    World->FindEntity("Rock 2").Destroy();
    CHECK(LWorldCommandsLibrary::MakeUniqueName(*World, "Rock") == "Rock 2");

    // An entity does not stand in its own way
    const FEntity Wall = World->FindEntity("Wall 8");
    LWorldCommandsLibrary::GiveFreeName(Wall);
    CHECK(Wall.GetName() == "Wall 8");
    const FEntity Second = World->CreateEntity("Wall 8");
    LWorldCommandsLibrary::GiveFreeName(Second);
    CHECK(Second.GetName() == "Wall 9");
}

TEST_CASE("Entities that are duplicated or pasted together get the names that they would get one by one")
{
    // Gaps, numbers out of order, equal names, and stems that look alike
    static constexpr FStringView Known[] = {"Rock 7", "Rock 3", "Rock", "Rock 12", "Rock 4", "Rock", "Rock 5", "Rock 2 2",
        "Rock 2", "Rock5", "Rock 05", "rock 3", "12", "Wall 7", "Wall 6", "Rock 0", "Rock 11", "Wall 6", "Rock 9", "Moss"};
    for (const bool bPaste : {false, true})
    {
        MAuthoringTestProject Project;
        const TUniquePtr<MWorld> Plain = MWorld::Create();
        TArray<FString> References;
        for (const FStringView Name : Known)
        {
            const FEntity Entity = MAuthoringTestProject::AddSprite(*Project.World, Name, MAuthoringTestProject::Gray);
            References.Add(FString::Format("#{}", Entity.GetNumber()));
        }
        Project.World->Each<CNameComponent>([&Plain](FEntity, const CNameComponent& Name)
        {
            (void)Plain->CreateEntity(Name.Name);
        });
        const FString List = FString::Join(References, ",");
        for (int32 Round = 0; Round < 3; ++Round)
        {
            // Pasted ones are all there before the first is named, and duplicates come one by one
            TArray<FEntity> Copies;
            for (const FStringView Name : Known)
            {
                Copies.Add(Plain->CreateEntity(Name));
                if (!bPaste)
                {
                    NamePlainly(*Plain, TArrayView<const FEntity>(&Copies.Last(), 1));
                }
            }
            if (bPaste)
            {
                NamePlainly(*Plain, Copies);
                REQUIRE(Project.Run(FString::Format("edit.copy --entities={}", List)).IsOk());
                REQUIRE(Project.Run("edit.paste").IsOk());
            }
            else
            {
                REQUIRE(Project.Run(FString::Format("entity.duplicate --entities={}", List)).IsOk());
            }
            TArray<FString> Before;
            TArray<FString> After;
            Plain->Each<CNameComponent>([&Before](FEntity, const CNameComponent& Name)
            {
                Before.Add(Name.Name);
            });
            Project.World->Each<CNameComponent>([&After](FEntity, const CNameComponent& Name)
            {
                After.Add(Name.Name);
            });
            Before.Sort();
            After.Sort();
            CHECK(After == Before);
        }
    }
}
