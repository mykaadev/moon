#include "Commands/Library/FWorldCommands.h"
#include "Components/Data/Components.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

TEST_CASE("A new entity gets the first number that no name has, counted on from the number of its own name")
{
    const TUniquePtr<MWorld> World = MWorld::Create();
    CHECK(FWorldCommands::MakeUniqueName(*World, "Rock") == "Rock");
    CHECK(FWorldCommands::MakeUniqueName(*World, "") == "");
    for (const FStringView Name : {"Rock", "Rock", "Rock 2", "Rock 4", "rock 3", "Rock5", "Wall 7", "Wall 8", "12", ""})
    {
        (void)World->CreateEntity(Name);
    }
    CHECK(FWorldCommands::MakeUniqueName(*World, "Rock") == "Rock 3");
    CHECK(FWorldCommands::MakeUniqueName(*World, "Rock 2") == "Rock 3");
    CHECK(FWorldCommands::MakeUniqueName(*World, "Rock 4") == "Rock 5");
    CHECK(FWorldCommands::MakeUniqueName(*World, "Rock 9") == "Rock 9");
    CHECK(FWorldCommands::MakeUniqueName(*World, "rock") == "rock");

    // Without the space the digits belong to the name, and a name of digits is one name
    CHECK(FWorldCommands::MakeUniqueName(*World, "Rock5") == "Rock5 2");
    CHECK(FWorldCommands::MakeUniqueName(*World, "Wall 7") == "Wall 9");
    CHECK(FWorldCommands::MakeUniqueName(*World, "12") == "12 2");
    CHECK(FWorldCommands::MakeUniqueName(*World, "") == " 2");

    // A name that is free again is given again
    World->FindEntity("Rock 2").Destroy();
    CHECK(FWorldCommands::MakeUniqueName(*World, "Rock") == "Rock 2");

    // An entity does not stand in its own way
    const MEntity Wall = World->FindEntity("Wall 8");
    FWorldCommands::GiveFreeName(Wall);
    CHECK(Wall.GetName() == "Wall 8");
    const MEntity Second = World->CreateEntity("Wall 8");
    FWorldCommands::GiveFreeName(Second);
    CHECK(Second.GetName() == "Wall 9");
}
