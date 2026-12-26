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

TEST_CASE("A TAnyOf holds one value of a type of its kind, and gives it to who asks for that type")
{
    TAnyOf<FTestEffect> Effect;
    CHECK_FALSE(Effect.IsSet());
    CHECK(Effect.Get() == nullptr);
    CHECK(Effect.Find<FTestHeal>() == nullptr);

    Effect = FTestHeal();
    Effect.Find<FTestHeal>()->Amount = 25;
    REQUIRE(Effect.Get() != nullptr);
    CHECK(Effect.Get()->GetScore() == 25);
    CHECK(Effect.Find<FTestWarm>() == nullptr);

    Effect.Set<FTestWarm>().Seconds = 5.0f;
    CHECK(Effect.Find<FTestHeal>() == nullptr);
    CHECK(Effect.Find<FTestWarm>()->Seconds == 5.0f);
    Effect.Reset();
    CHECK_FALSE(Effect.IsSet());
}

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

TEST_CASE("A property of any type describes its kind, whose types have names, groups and tooltips")
{
    const FStructInfo& Item = LReflectionLibrary::GetStruct<FTestEffectItem>();
    {
        const FTestEffects Effects;
        const FPropertyInfo& OnUse = Item.Properties[0];
        CHECK(OnUse.Type == EPropertyType::AnyOf);
        REQUIRE(OnUse.Kind == &LReflectionLibrary::GetKind<FTestEffect>());
        CHECK(Item.Properties[1].List->Element.Kind == OnUse.Kind);
        CHECK(OnUse.Kind->GetBase().DisplayName == "Item Effect");
        REQUIRE(OnUse.Kind->GetEntries().Num() == 3);
        const FKindEntry* const Heal = OnUse.Kind->Find("heal");
        REQUIRE(Heal != nullptr);
        CHECK(OnUse.Kind->Find("Mend") == Heal);
        CHECK(OnUse.Kind->Find("Hurt") == nullptr);
        CHECK(Heal->Type->Struct->Category == "Body");
        CHECK(Heal->Type->Struct->Tooltip == "Gives health back");
        CHECK(Effects.Kinds.GetStructs().Num() == 3);

        // A second registry adds the same types, and takes back only its own use of them
        {
            const FTestEffects Others;
            CHECK(OnUse.Kind->GetEntries().Num() == 3);
        }
        CHECK(OnUse.Kind->GetEntries().Num() == 3);
    }
    CHECK(Item.Properties[0].Kind->GetEntries().IsEmpty());
}

TEST_CASE("A value of any type is one line of text with its type and what differs from its defaults")
{
    const FTestEffects Effects;
    FTestEffectItem Item;
    CHECK(FTestEffects::Write(Item).IsEmpty());

    FTestHeal Heal;
    Heal.Amount = 25;
    Heal.Place.Location = FVector(0.0f, 0.0f, 0.0f);
    Item.OnUse = Heal;
    Item.OnEat.Add(FTestHeal());
    Item.OnEat.Add(TAnyOf<FTestEffect>());
    FTestAll All;
    All.Each.Add(FTestWarm());
    Item.OnEat.Add(All);
    const FString Text = FTestEffects::Write(Item);
    CHECK(Text == "OnUse = { Type = \"Heal\", Amount = 25, Place.Location = [0.0, 0.0, 0.0] }\n"
                  "OnEat = [\n"
                  "    { Type = \"Heal\" },\n"
                  "    {},\n"
                  "    { Type = \"All\", Each = [{ Type = \"Warm\" }] },\n"
                  "]\n");

    const FTestEffectItem Again = FTestEffects::Read(Text);
    CHECK(Again.OnUse == Item.OnUse);
    CHECK(Again.OnEat.Num() == 3);
    CHECK(FTestEffects::Write(Again) == Text);
    CHECK(FTestEffects::FindProblems(Again).IsEmpty());

    // Only a save game holds what is for save games
    Item.OnUse.Find<FTestHeal>()->TimesUsed = 4;
    CHECK_FALSE(FTestEffects::Write(Item).Contains("TimesUsed"));
    CHECK(FTestEffects::Write(Item, true).Contains("TimesUsed = 4"));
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

TEST_CASE("A type's old name reads as the type, and is written with the new one")
{
    const FTestEffects Effects;
    const FTestEffectItem Item = FTestEffects::Read("OnUse = { Type = \"Mend\", Amount = 3 }\n");
    REQUIRE(Item.OnUse.Find<FTestHeal>() != nullptr);
    CHECK(FTestEffects::Write(Item) == "OnUse = { Type = \"Heal\", Amount = 3 }\n");
}

TEST_CASE("A value of any type keeps the keys that its type does not have")
{
    const FTestEffects Effects;
    TArray<FString> Unknown;
    const FString Text = "OnUse = { Type = \"Heal\", Amount = 3, Amout = 25, Place.Corner.Side = 2, Place.Room = \"Hall\" }\n";
    FTestEffectItem Item = FTestEffects::Read(Text, &Unknown);
    CHECK(Unknown.IsEmpty());
    REQUIRE(Item.OnUse.Find<FTestHeal>() != nullptr);
    CHECK(Item.OnUse.Find<FTestHeal>()->Amount == 3);
    CHECK(FTestEffects::FindProblems(Item)[0].Message == "has 'Amout', 'Place.Corner.Side', 'Place.Room', which Heal does not have");
    CHECK(FTestEffects::Write(Item) == Text);

    // It is there after a change of a value too, but not after another type
    Item.OnUse.Find<FTestHeal>()->Amount = 4;
    CHECK(FTestEffects::Write(Item).Contains("Amout = 25"));
    Item.OnUse = FTestWarm();
    CHECK(FTestEffects::Write(Item) == "OnUse = { Type = \"Warm\" }\n");
}

TEST_CASE("A bad value inside a value of any type spares the rest of the file, and stays as text")
{
    const FTestEffects Effects;
    const FTestEffectItem Item = FTestEffects::Read("OnUse = { Type = \"Heal\", Amount = \"much\" }\nOnEat = [5, { Amount = 5 }, { Type = \"Warm\" }]\nPrice = 9\n");
    CHECK(Item.Price == 9);
    CHECK_FALSE(Item.OnUse.IsSet());
    CHECK(Item.OnEat[2].Find<FTestWarm>() != nullptr);
    const TArray<FPropertyProblem> Problems = FTestEffects::FindProblems(Item);
    REQUIRE(Problems.Num() == 3);
    CHECK(Problems[0].Message == "cannot read its Heal: Amount must be a whole number between -2147483648 and 2147483647");
    CHECK(FTestEffects::Write(Item) == "OnUse = { Type = \"Heal\", Amount = \"much\" }\nOnEat = [\n    5,\n    { Amount = 5 },\n    { Type = \"Warm\" },\n]\nPrice = 9\n");
}

TEST_CASE("Another type for a value keeps the properties that both types have")
{
    const FTestEffects Effects;
    const FKindInfo& Kind = LReflectionLibrary::GetKind<FTestEffect>();
    FTestHeal Heal;
    Heal.Amount = 25;
    Heal.Range = 8.0f;
    TAnyOf<FTestEffect> Effect = Heal;
    Effect.ChangeType(*Kind.Find("Warm")->Type);
    REQUIRE(Effect.Find<FTestWarm>() != nullptr);
    CHECK(Effect.Find<FTestWarm>()->Range == 8.0f);
    CHECK(Effect.Find<FTestWarm>()->Seconds == 60.0f);

    // Amount is a text here and a number there
    CHECK(Effect.Find<FTestWarm>()->Amount == "a lot");
}
