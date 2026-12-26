#include "AnyOfTestTypes.h"
#include "Core/Modules/Registries/MKindRegistry.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"

#include <doctest/doctest.h>

// The kind of the tests with its types, for as long as it lives
struct FTestEffects final
{
    FTestEffects()
    {
        Kinds.Register<FTestEffect, FTestHeal>("Heal", {"Mend"});
        Kinds.Register<FTestEffect, FTestWarm>("Warm");
        Kinds.Register<FTestEffect, FTestAll>("All");
    }

    /** Item as text */
    [[nodiscard]] static FString Write(const FTestEffectItem& Item, bool bForSaveGame = false)
    {
        return LPropertyTextLibrary::Write(LReflectionLibrary::GetStruct<FTestEffectItem>(), &Item, bForSaveGame);
    }

    /** The item that Text holds, which must read without an error */
    [[nodiscard]] static FTestEffectItem Read(FStringView Text, TArray<FString>* OutUnknown = nullptr)
    {
        FTestEffectItem Item;
        const TResult<void> Read = LPropertyTextLibrary::Read(LReflectionLibrary::GetStruct<FTestEffectItem>(), &Item, Text, "", OutUnknown);
        CHECK(Read.IsOk());
        return Item;
    }

    /** What Item could not read */
    [[nodiscard]] static TArray<FPropertyProblem> FindProblems(const FTestEffectItem& Item)
    {
        return LPropertyTextLibrary::FindProblems(LReflectionLibrary::GetStruct<FTestEffectItem>(), &Item);
    }

    MKindRegistry Kinds;
};

TEST_CASE("A copy of a TAnyOf has a value of its own, also what is no property, and equal ones are equal")
{
    TAnyOf<FTestEffect> First = FTestHeal();
    First.Find<FTestHeal>()->Secret = 7;
    TAnyOf<FTestEffect> Second = First;
    CHECK(Second == First);
    CHECK(Second.Find<FTestHeal>() != First.Find<FTestHeal>());
    CHECK(Second.Find<FTestHeal>()->Secret == 7);

    Second.Find<FTestHeal>()->Place.Floor = 9;
    CHECK_FALSE(Second == First);
    CHECK_FALSE(Second == TAnyOf<FTestEffect>());
    CHECK_FALSE(TAnyOf<FTestEffect>(FTestWarm()) == First);
    CHECK(TAnyOf<FTestEffect>() == TAnyOf<FTestEffect>());

    // A value may take the place of the one that holds it
    TAnyOf<FTestEffect> Outer = FTestAll();
    Outer.Find<FTestAll>()->Each.Add(First);
    const TAnyOf<FTestEffect>& Inner = Outer.Find<FTestAll>()->Each[0];
    Outer = Inner;
    CHECK(Outer == First);

    // Also by a move, which leaves nothing of the old value behind
    const int32 Alive = FTestAlive::Count;
    Outer = FTestAll();
    Outer.Find<FTestAll>()->Each.Add(First);
    Outer = MoveTemp(Outer.Find<FTestAll>()->Each[0]);
    CHECK(Outer == First);
    CHECK(FTestAlive::Count == Alive);
}

TEST_CASE("Text of a type that nothing knows now stays, and works again when the type is there")
{
    const FString Text = "OnUse = { Type = \"Heal\", Amount = 25, Place.Floor = 7 }\nOnEat = [\n    { Type = \"Warm\" },\n]\n";
    FString Kept;
    {
        const FTestEffectItem Item = FTestEffects::Read(Text);
        CHECK_FALSE(Item.OnUse.IsSet());
        CHECK_FALSE(Item.OnUse == TAnyOf<FTestEffect>());
        const TArray<FPropertyProblem> Problems = FTestEffects::FindProblems(Item);
        REQUIRE(Problems.Num() == 2);
        CHECK(Problems[0].Path == "OnUse");
        CHECK(Problems[0].Message == "names the type 'Heal', which Item Effect does not have");
        CHECK(Problems[1].Path == "OnEat[0]");
        Kept = FTestEffects::Write(Item);
        CHECK(FTestEffects::Write(FTestEffects::Read(Kept)) == Kept);
    }
    const FTestEffects Effects;
    CHECK(FTestEffects::Write(FTestEffects::Read(Kept)) == Text);
}
