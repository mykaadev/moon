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
