#include "Reflection/Library/FReflection.h"

#include <doctest/doctest.h>

// A position with properties of its own, held by FReflectedHealth
struct FReflectedSpot final
{
    MPROPERTY(EditAnywhere)
    FVector2 Position{1.0f, 2.0f};

    MPROPERTY(EditAnywhere)
    int32 Floor = 3;
};

// A type with each kind of marker
struct MSTRUCT(DisplayName("Health")) FReflectedHealth final
{
    MPROPERTY(EditAnywhere, Category("Health"), ClampMin(0.0f), ClampMax(500.0f), Tooltip("Hit points"))
    float MaxHealth = 100.0f;

    MPROPERTY(VisibleAnywhere, Transient)
    bool bIsDead = false;

    MPROPERTY(SaveGame, Redirect("Deaths"))
    int32 TimesDied = 0;

    MPROPERTY()
    FString Title = "Miner";

    MPROPERTY(EditAnywhere)
    FReflectedSpot Spawn;

    float NotAProperty = 7.0f;
};

TEST_CASE("Reflection describes a type's marked members, in order, with their specifiers")
{
    const FStructInfo& Health = FReflection::GetStruct<FReflectedHealth>();
    CHECK(Health.Name == "FReflectedHealth");
    CHECK(Health.DisplayName == "Health");
    REQUIRE(Health.Properties.Num() == 5);
    CHECK(&Health == &FReflection::GetStruct<FReflectedHealth>());

    const FPropertyInfo& MaxHealth = Health.Properties[0];
    CHECK(MaxHealth.Name == "MaxHealth");
    CHECK(MaxHealth.DisplayName == "Max Health");
    CHECK(MaxHealth.Kind == EPropertyKind::Float);
    CHECK(MaxHealth.Category == "Health");
    CHECK(MaxHealth.Tooltip == "Hit points");
    CHECK(MaxHealth.bEditable);
    CHECK(MaxHealth.bVisible);
    CHECK(MaxHealth.ClampMin.Get(-1.0f) == 0.0f);
    CHECK(MaxHealth.ClampMax.Get(-1.0f) == 500.0f);

    const FPropertyInfo& IsDead = Health.Properties[1];
    CHECK(IsDead.DisplayName == "Is Dead");
    CHECK(IsDead.Kind == EPropertyKind::Bool);
    CHECK_FALSE(IsDead.bEditable);
    CHECK(IsDead.bVisible);
    CHECK(IsDead.bTransient);

    const FPropertyInfo& TimesDied = Health.Properties[2];
    CHECK(TimesDied.Kind == EPropertyKind::Int32);
    CHECK(TimesDied.bSaveGame);
    CHECK(TimesDied.Redirect == "Deaths");
    CHECK_FALSE(TimesDied.bVisible);

    CHECK(Health.Properties[3].Kind == EPropertyKind::String);
    CHECK_FALSE(Health.Properties[3].ClampMin.IsSet());

    const FPropertyInfo& Spawn = Health.Properties[4];
    CHECK(Spawn.Kind == EPropertyKind::Struct);
    REQUIRE(Spawn.Struct == &FReflection::GetStruct<FReflectedSpot>());
    CHECK(Spawn.Struct->Properties[0].Kind == EPropertyKind::Vector2);
    CHECK(FReflection::IsReflected<FReflectedHealth>());
    CHECK_FALSE(FReflection::IsReflected<FVector>());
}

TEST_CASE("Reflected properties read and write the members of an instance, and know their defaults")
{
    const FStructInfo& Health = FReflection::GetStruct<FReflectedHealth>();
    FReflectedHealth Miner;
    CHECK(FReflection::IsDefault(Health, Health.Properties[0], &Miner));
    CHECK(FReflection::IsDefault(Health, Health.Properties[4], &Miner));

    Health.Properties[0].Get<float>(&Miner) = 250.0f;
    Health.Properties[3].Get<FString>(&Miner) = "Captain";
    CHECK(Miner.MaxHealth == 250.0f);
    CHECK(Miner.Title == "Captain");
    CHECK_FALSE(FReflection::IsDefault(Health, Health.Properties[0], &Miner));

    // A struct differs from its default when any of its properties does
    const FPropertyInfo& Spawn = Health.Properties[4];
    void* const SpawnValue = Spawn.GetAddress(&Miner);
    Spawn.Struct->Properties[1].Get<int32>(SpawnValue) = 9;
    CHECK(Miner.Spawn.Floor == 9);
    CHECK_FALSE(FReflection::IsDefault(Health, Spawn, &Miner));

    // Resetting copies the default back, whole structs included
    FReflection::ResetToDefault(Health, Spawn, &Miner);
    CHECK(Miner.Spawn.Floor == 3);
    FReflection::ResetToDefault(Health, Health.Properties[3], &Miner);
    CHECK(Miner.Title == "Miner");
    CHECK(Miner.MaxHealth == 250.0f);
}

TEST_CASE("Display names put spaces between words and drop naming prefixes")
{
    CHECK(FReflection::MakePropertyDisplayName("MaxHealth", false) == "Max Health");
    CHECK(FReflection::MakePropertyDisplayName("bVisible", true) == "Visible");
    CHECK(FReflection::MakePropertyDisplayName("bVisible", false) == "b Visible");
    CHECK(FReflection::MakePropertyDisplayName("HTTPServer", false) == "HTTP Server");
    CHECK(FReflection::MakePropertyDisplayName("Slot2", false) == "Slot 2");
    CHECK(FReflection::MakeTypeDisplayName("FSpriteComponent") == "Sprite");
    CHECK(FReflection::MakeTypeDisplayName("FMiningRunComponent") == "Mining Run");
    CHECK(FReflection::MakeTypeDisplayName("Component") == "Component");
}
