#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "ReflectionTestTypes.h"

#include <doctest/doctest.h>

TEST_CASE("Reflection describes a type's marked members, in order, with their specifiers")
{
    const FStructInfo& Health = LReflectionLibrary::GetStruct<FReflectedHealth>();
    CHECK(Health.Name == "FReflectedHealth");
    CHECK(Health.DisplayName == "Health");
    REQUIRE(Health.Properties.Num() == 5);
    CHECK(&Health == &LReflectionLibrary::GetStruct<FReflectedHealth>());

    const FPropertyInfo& MaxHealth = Health.Properties[0];
    CHECK(MaxHealth.Name == "MaxHealth");
    CHECK(MaxHealth.DisplayName == "Max Health");
    CHECK(MaxHealth.Type == EPropertyType::Float);
    CHECK(MaxHealth.Category == "Health");
    CHECK(MaxHealth.Tooltip == "Hit points");
    CHECK(MaxHealth.bEditable);
    CHECK(MaxHealth.bVisible);
    CHECK(MaxHealth.ClampMin.Get(-1.0f) == 0.0f);
    CHECK(MaxHealth.ClampMax.Get(-1.0f) == 500.0f);

    const FPropertyInfo& IsDead = Health.Properties[1];
    CHECK(IsDead.DisplayName == "Is Dead");
    CHECK(IsDead.Type == EPropertyType::Bool);
    CHECK_FALSE(IsDead.bEditable);
    CHECK(IsDead.bVisible);
    CHECK(IsDead.bTransient);

    const FPropertyInfo& TimesDied = Health.Properties[2];
    CHECK(TimesDied.Type == EPropertyType::Int32);
    CHECK(TimesDied.bSaveGame);
    CHECK(TimesDied.Redirect == "Deaths");
    CHECK_FALSE(TimesDied.bVisible);

    CHECK(Health.Properties[3].Type == EPropertyType::String);
    CHECK_FALSE(Health.Properties[3].ClampMin.IsSet());

    const FPropertyInfo& Spawn = Health.Properties[4];
    CHECK(Spawn.Type == EPropertyType::Struct);
    REQUIRE(Spawn.Struct == &LReflectionLibrary::GetStruct<FReflectedSpot>());
    CHECK(Spawn.Struct->Properties[0].Type == EPropertyType::Vector2);
}

TEST_CASE("Reflected properties read and write the members of an instance, and know their defaults")
{
    const FStructInfo& Health = LReflectionLibrary::GetStruct<FReflectedHealth>();
    FReflectedHealth Miner;
    CHECK(LReflectionLibrary::IsDefault(Health, Health.Properties[0], &Miner));
    CHECK(LReflectionLibrary::IsDefault(Health, Health.Properties[4], &Miner));

    Health.Properties[0].GetValue<float>(&Miner) = 250.0f;
    Health.Properties[3].GetValue<FString>(&Miner) = "Captain";
    CHECK(Miner.MaxHealth == 250.0f);
    CHECK(Miner.Title == "Captain");
    CHECK_FALSE(LReflectionLibrary::IsDefault(Health, Health.Properties[0], &Miner));

    // A struct differs from its default when any of its properties does
    const FPropertyInfo& Spawn = Health.Properties[4];
    void* const SpawnValue = Spawn.GetAddress(&Miner);
    Spawn.Struct->Properties[1].GetValue<int32>(SpawnValue) = 9;
    CHECK(Miner.Spawn.Floor == 9);
    CHECK_FALSE(LReflectionLibrary::IsDefault(Health, Spawn, &Miner));

    // Resetting copies the default back, whole structs included
    LReflectionLibrary::ResetToDefault(Health, Spawn, &Miner);
    CHECK(Miner.Spawn.Floor == 3);
    LReflectionLibrary::ResetToDefault(Health, Health.Properties[3], &Miner);
    CHECK(Miner.Title == "Miner");
    CHECK(Miner.MaxHealth == 250.0f);
}

TEST_CASE("Edit conditions show a property for a sibling bool, its opposite, or enum values")
{
    const FStructInfo& Shaped = LReflectionLibrary::GetStruct<FReflectedShaped>();
    const FPropertyInfo& Size = Shaped.Properties[2];
    const FPropertyInfo& Radius = Shaped.Properties[3];
    const FPropertyInfo& Wall = Shaped.Properties[4];
    const FPropertyInfo& Density = Shaped.Properties[5];
    CHECK(Size.Units == "cm");
    CHECK(Size.ConditionProperty == 0);
    CHECK(Wall.ConditionProperty == 1);

    FReflectedShaped Value;
    CHECK(LReflectionLibrary::IsConditionMet(Shaped, Shaped.Properties[0], &Value));
    CHECK(LReflectionLibrary::IsConditionMet(Shaped, Size, &Value));
    CHECK_FALSE(LReflectionLibrary::IsConditionMet(Shaped, Radius, &Value));
    CHECK_FALSE(LReflectionLibrary::IsConditionMet(Shaped, Wall, &Value));
    CHECK(LReflectionLibrary::IsConditionMet(Shaped, Density, &Value));

    Value.Shape = EReflectedShape::Capsule;
    Value.bHollow = true;
    CHECK_FALSE(LReflectionLibrary::IsConditionMet(Shaped, Size, &Value));
    CHECK(LReflectionLibrary::IsConditionMet(Shaped, Radius, &Value));
    CHECK(LReflectionLibrary::IsConditionMet(Shaped, Wall, &Value));
    CHECK_FALSE(LReflectionLibrary::IsConditionMet(Shaped, Density, &Value));

    Value.Shape = EReflectedShape::Mesh;
    CHECK_FALSE(LReflectionLibrary::IsConditionMet(Shaped, Size, &Value));
    CHECK_FALSE(LReflectionLibrary::IsConditionMet(Shaped, Radius, &Value));
}

TEST_CASE("A TArray property is a list whose element carries the member's units, limits and struct")
{
    const FStructInfo& Shaped = LReflectionLibrary::GetStruct<FReflectedShaped>();
    const FPropertyInfo& Steps = Shaped.Properties[6];
    const FPropertyInfo& Spots = Shaped.Properties[7];
    REQUIRE(Steps.Type == EPropertyType::List);
    REQUIRE(Steps.List != nullptr);
    CHECK(Steps.List->Element.Type == EPropertyType::Float);
    CHECK(Steps.List->Element.Units == "cm");
    CHECK(Steps.List->Element.ClampMin.Get(0.0f) == 1.0f);
    REQUIRE(Spots.Type == EPropertyType::List);
    CHECK(Spots.List->Element.Type == EPropertyType::Struct);
    CHECK(Spots.List->Element.Struct == &LReflectionLibrary::GetStruct<FReflectedSpot>());

    // The functions reach the elements without naming their type
    FReflectedShaped Value;
    void* const List = Spots.GetAddress(&Value);
    Spots.List->SetNum(List, 3);
    CHECK(Value.Spots.Num() == 3);
    static_cast<FReflectedSpot*>(Spots.List->GetElement(List, 2))->Floor = 7;
    Spots.List->MoveElement(List, 2, 0);
    CHECK(Spots.List->GetNum(List) == 3);
    CHECK(Value.Spots[0].Floor == 7);
    CHECK(Value.Spots[2].Floor == 3);
}

TEST_CASE("Lists compare by count, then element by element, and copy whole")
{
    const FStructInfo& Shaped = LReflectionLibrary::GetStruct<FReflectedShaped>();
    const FPropertyInfo& Spots = Shaped.Properties[7];
    FReflectedShaped A;
    FReflectedShaped B;
    CHECK(LReflectionLibrary::IsEqual(Spots, &A, &B));
    A.Spots.SetNum(2);
    CHECK_FALSE(LReflectionLibrary::IsEqual(Spots, &A, &B));
    CHECK_FALSE(LReflectionLibrary::IsDefault(Shaped, Spots, &A));
    B.Spots.SetNum(2);
    CHECK(LReflectionLibrary::IsEqual(Spots, &A, &B));
    A.Spots[1].Position = FVector2(5.0f, 6.0f);
    CHECK_FALSE(LReflectionLibrary::IsEqual(Spots, &A, &B));

    LReflectionLibrary::Copy(Spots, &B, &A);
    CHECK(LReflectionLibrary::IsEqual(Spots, &A, &B));
    CHECK(B.Spots[1].Position == FVector2(5.0f, 6.0f));
    LReflectionLibrary::ResetToDefault(Shaped, Spots, &B);
    CHECK(B.Spots.IsEmpty());
}

TEST_CASE("Display names put spaces between words and drop naming prefixes")
{
    CHECK(LReflectionLibrary::MakePropertyDisplayName("MaxHealth", false) == "Max Health");
    CHECK(LReflectionLibrary::MakePropertyDisplayName("bVisible", true) == "Visible");
    CHECK(LReflectionLibrary::MakePropertyDisplayName("bVisible", false) == "b Visible");
    CHECK(LReflectionLibrary::MakePropertyDisplayName("HTTPServer", false) == "HTTP Server");
    CHECK(LReflectionLibrary::MakePropertyDisplayName("Slot2", false) == "Slot 2");
    CHECK(LReflectionLibrary::MakeTypeDisplayName("CSpriteComponent") == "Sprite");
    CHECK(LReflectionLibrary::MakeTypeDisplayName("CMiningRunComponent") == "Mining Run");
    CHECK(LReflectionLibrary::MakeTypeDisplayName("Component") == "Component");
    CHECK(LReflectionLibrary::GetShortName("CBody3DComponent") == "Body3D");
    CHECK(LReflectionLibrary::GetShortName("BFollowCameraBehavior") == "FollowCamera");
    CHECK(LReflectionLibrary::GetShortName("FWheel") == "Wheel");
    CHECK(LReflectionLibrary::GetShortName("CComponent") == "Component");
}

TEST_CASE("Properties follow the #if branches of their header")
{
    const FStructInfo& Branches = LReflectionLibrary::GetStruct<FReflectedBranches>();
    REQUIRE(Branches.Properties.Num() == 1);
    CHECK(Branches.Properties[0].Name == "Kept");
}

TEST_CASE("Localized gives a text and the texts of a list their category")
{
    const TArray<FPropertyInfo>& Words = LReflectionLibrary::GetStruct<FReflectedWords>().Properties;
    CHECK(Words[0].LocalizedCategory == "Items.Names");
    CHECK(Words[1].LocalizedCategory == "Items.Lines");
    CHECK(Words[1].List->Element.LocalizedCategory == "Items.Lines");
    CHECK(Words[2].LocalizedCategory.IsEmpty());
}

TEST_CASE("Localized on something without words for players is a mistake")
{
    FPropertyInfo Property = LReflectionLibrary::GetStruct<FReflectedWords>().Properties[0];
    CHECK(LReflectionLibrary::FindSpecifierMistake(Property).IsEmpty());
    for (const char* const Wrong : {"Items.", ".Items", "Items..Names", "Items Names", "Items#1"})
    {
        Property.LocalizedCategory = Wrong;
        CHECK(LReflectionLibrary::FindSpecifierMistake(Property).Contains("such as Items.Names"));
    }
    Property.LocalizedCategory = "Items";
    CHECK(LReflectionLibrary::FindSpecifierMistake(Property).IsEmpty());
    Property.bSetting = true;
    CHECK(LReflectionLibrary::FindSpecifierMistake(Property).Contains("Setting"));

    // A number, and a list of numbers
    FPropertyInfo Radius = *LReflectionLibrary::GetStruct<FReflectedShaped>().Properties.FindByPredicate([](const FPropertyInfo& Each)
    {
        return Each.Name == "Radius";
    });
    FPropertyInfo Steps = *LReflectionLibrary::GetStruct<FReflectedShaped>().Properties.FindByPredicate([](const FPropertyInfo& Each)
    {
        return Each.Name == "Steps";
    });
    CHECK(LReflectionLibrary::FindSpecifierMistake(Radius).IsEmpty());
    Radius.LocalizedCategory = "Items";
    Steps.LocalizedCategory = "Items";
    CHECK(LReflectionLibrary::FindSpecifierMistake(Radius).Contains("FString"));
    CHECK(LReflectionLibrary::FindSpecifierMistake(Steps).Contains("FString"));
}
