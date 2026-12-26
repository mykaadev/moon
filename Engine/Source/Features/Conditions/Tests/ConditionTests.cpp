#include "Conditions/Libraries/LConditionsLibrary.h"
#include "Conditions/Types/Conditions.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

#include <doctest/doctest.h>

/** A condition that the value Name is How to With */
static FValueCondition MakeValue(FStringView Name, EComparison How, FStringView With)
{
    FValueCondition Condition;
    Condition.Name = FString(Name);
    Condition.Is = How;
    Condition.With = FString(With);
    return Condition;
}

TEST_CASE("Conditions: a property of the entity, of its child and of another entity")
{
    const MComponentRegistry Types;
    const TUniquePtr<MWorld> World = MWorld::Create(&Types);
    const FEntity Door = World->CreateEntity("Door");
    Door.FindOrAddComponent<CTransformComponent>();
    const FEntity Handle = World->CreateEntity("Handle");
    Handle.AddComponent<CSpriteComponent>().Piece = FString("Down");
    REQUIRE(Handle.SetParent(Door));
    const FEntity Hero = World->CreateEntity("Hero");
    Hero.FindOrAddComponent<CTransformComponent>().Local.Location = FVector(300.0f, 0.0f, 0.0f);
    FConditionRun Run;
    Run.Entity = Door;

    FPropertyCondition Property;
    Property.Property = "Transform.Local.Location.X";
    Property.With = "0";
    CHECK(Property.IsTrue(Run));
    CHECK(Property.GetText() == "Location.X = 0");
    Property.Who = "Hero";
    CHECK_FALSE(Property.IsTrue(Run));
    CHECK(Property.GetNow(Run) == "300");
    Property.Who = "Handle";
    Property.Property = "Sprite.Piece";
    Property.With = "down";
    CHECK(Property.IsTrue(Run));
    Property.Who = "Nobody";
    CHECK_FALSE(Property.IsTrue(Run));

    FNearCondition Near;
    CHECK_FALSE(Near.IsTrue(Run));
    Near.Who = "Hero";
    CHECK_FALSE(Near.IsTrue(Run));
    CHECK(Near.GetNow(Run) == "300 cm");
    Near.Distance = 300.0f;
    CHECK(Near.IsTrue(Run));

    // A preview runs without an entity
    const FConditionRun Preview;
    CHECK_FALSE(Near.IsTrue(Preview));
    CHECK(Near.GetNow(Preview) == "no entity 'Hero'");
    CHECK_FALSE(Property.IsTrue(Preview));
}

TEST_CASE("Conditions: All Of, Any Of and Not hold others, and say which do not hold")
{
    FNamedValue Speed;
    Speed.Name = "Speed";
    Speed.Number.X = 3.0f;
    FConditionRun Run;
    Run.Values = TArrayView<const FNamedValue>(&Speed, 1);

    FAllCondition All;
    All.Conditions.Add(MakeValue("Speed", EComparison::More, "2"));
    All.Conditions.Add(MakeValue("Speed", EComparison::More, "5"));
    CHECK_FALSE(All.IsTrue(Run));
    CHECK(All.GetText() == "(Speed > 2 and Speed > 5)");
    CHECK(All.GetNow(Run) == "Speed > 5 (3 now)");
    FAnyCondition Any;
    Any.Conditions = All.Conditions;
    CHECK(Any.IsTrue(Run));
    FNotCondition Not;
    CHECK_FALSE(Not.IsTrue(Run));
    Not.Condition = TAnyOf<FCondition>(Any);
    CHECK_FALSE(Not.IsTrue(Run));
    CHECK(Not.GetText() == "not (Speed > 2 or Speed > 5)");

    // An empty place never holds, and an empty list always does
    CHECK(LConditionsLibrary::AreTrue({}, Run));
    CHECK_FALSE(FAnyCondition().IsTrue(Run));
    TArray<TAnyOf<FCondition>> Empty;
    Empty.Emplace();
    CHECK_FALSE(LConditionsLibrary::AreTrue(Empty, Run));
    CHECK_FALSE(LConditionsLibrary::FindProblem(Empty).IsEmpty());
}
