#include "Reflection/Library/FPropertyText.h"

#include <doctest/doctest.h>

#include <cstring>

// How big a thing is
enum class ESavedSize : uint8
{
    Small,
    Medium,
    VeryLarge = 7,
};

// Where a thing starts, held by FSavedThing
struct FSavedPlace final
{
    MPROPERTY(EditAnywhere)
    FVector Location{};

    MPROPERTY(EditAnywhere)
    FQuat Rotation{};
};

// A type with each kind of value that the text holds
struct FSavedThing final
{
    MPROPERTY(EditAnywhere)
    bool bVisible = true;

    MPROPERTY(EditAnywhere, Redirect("Count"))
    int32 Amount = 1;

    MPROPERTY(EditAnywhere)
    float Speed = 2.5f;

    MPROPERTY(EditAnywhere)
    FString Label = "Thing";

    MPROPERTY(EditAnywhere)
    FVector2 Size{100.0f, 100.0f};

    MPROPERTY(EditAnywhere)
    FColor Tint{255, 255, 255, 255};

    MPROPERTY(EditAnywhere)
    FSavedPlace Place;

    MPROPERTY(VisibleAnywhere, Transient)
    float Age = 0.0f;

    MPROPERTY(SaveGame)
    int32 Score = 0;

    MPROPERTY(EditAnywhere)
    ESavedSize Kind = ESavedSize::Small;
};

// Each property of A equals that of B
static bool AreAllEqual(const FSavedThing& A, const FSavedThing& B)
{
    for (const FPropertyInfo& Property : FReflection::GetStruct<FSavedThing>().Properties)
    {
        if (!FReflection::IsEqual(Property, &A, &B))
        {
            return false;
        }
    }
    return true;
}

TEST_CASE("Property text writes only the values that differ from the defaults, in order")
{
    const FStructInfo& Thing = FReflection::GetStruct<FSavedThing>();
    FSavedThing Value;
    CHECK(FPropertyText::Write(Thing, &Value).IsEmpty());

    Value.bVisible = false;
    Value.Speed = 0.1f;
    Value.Label = "A \"quoted\"\tname\\";
    Value.Tint = FColor{255, 128, 0, 64};
    Value.Place.Location = FVector{1.0f, -2.5f, 1.0e20f};
    Value.Age = 9.0f;
    Value.Score = 40;
    CHECK(FPropertyText::Write(Thing, &Value)
        == "bVisible = false\n"
           "Speed = 0.1\n"
           "Label = \"A \\\"quoted\\\"\\tname\\\\\"\n"
           "Tint = \"#FF800040\"\n"
           "Place.Location = [1.0, -2.5, 1e+20]\n");
    CHECK(FPropertyText::Write(Thing, &Value, true).EndsWith("Score = 40\n"));
}

TEST_CASE("Property text reads back to the same values, and writes the same text again")
{
    const FStructInfo& Thing = FReflection::GetStruct<FSavedThing>();
    FSavedThing Value;
    Value.bVisible = false;
    Value.Amount = -2147483647 - 1;
    Value.Speed = 1.0f / 3.0f;
    Value.Label = "Line one\nline two \xC3\xA9";
    Value.Size = FVector2{0.0f, -0.0f};
    Value.Tint = FColor{1, 2, 3, 4};
    Value.Place.Location = FVector{1.0e-30f, 3.4e38f, -7.0f};
    Value.Place.Rotation = FQuat{0.1f, 0.2f, 0.3f, 0.927362f};
    Value.Score = 3;

    for (const bool bForSaveGame : {false, true})
    {
        const FString Text = FPropertyText::Write(Thing, &Value, bForSaveGame);
        FSavedThing Read;
        REQUIRE(FPropertyText::Read(Thing, &Read, Text).IsOk());
        CHECK(FPropertyText::Write(Thing, &Read, bForSaveGame) == Text);
        CHECK(Read.Score == (bForSaveGame ? 3 : 0));
        Read.Score = Value.Score;
        CHECK(AreAllEqual(Read, Value));
    }
}

TEST_CASE("Property text reads back floats that a double would round twice, and single values")
{
    // 7.038531e-26 is the shortest text of a float that reading through a double rounds to its neighbor
    const FStructInfo& Thing = FReflection::GetStruct<FSavedThing>();
    uint32 Bits = 0x15AE43FDu;
    float Tricky = 0.0f;
    std::memcpy(&Tricky, &Bits, sizeof(Tricky));
    FSavedThing Value;
    Value.Speed = Tricky;
    Value.Place.Location = FVector{Tricky, -Tricky, 0.0f};
    FSavedThing Read;
    REQUIRE(FPropertyText::Read(Thing, &Read, FPropertyText::Write(Thing, &Value)).IsOk());
    std::memcpy(&Bits, &Read.Speed, sizeof(Bits));
    CHECK(Bits == 0x15AE43FDu);
    CHECK(Read.Place.Location == Value.Place.Location);

    const FPropertyInfo& Size = Thing.Properties[4];
    REQUIRE(FPropertyText::ReadValue(Size, &Read.Size, "[3, 4.5]").IsOk());
    CHECK(Read.Size == FVector2{3.0f, 4.5f});
    CHECK(FPropertyText::ReadValue(Size, &Read.Size, "[1, \"x\"]").IsError());
    CHECK(Read.Size == FVector2{3.0f, 4.5f});
    CHECK(FPropertyText::ReadValue(Size, &Read.Size, "[1, 2]\nSpeed = 3").IsError());
    REQUIRE(FPropertyText::ReadValue(Thing.Properties[6], &Read.Place, "{ Location = [5, 6, 7] }").IsOk());
    CHECK(Read.Place.Location == FVector{5.0f, 6.0f, 7.0f});
    CHECK(FPropertyText::WriteValue(Size, &Read.Size) == "[3.0, 4.5]");
}

TEST_CASE("Enums are properties that save by the name of their value")
{
    const FStructInfo& Thing = FReflection::GetStruct<FSavedThing>();
    const FPropertyInfo& Kind = Thing.Properties[Thing.Properties.Num() - 1];
    REQUIRE(Kind.Kind == EPropertyKind::Enum);
    REQUIRE(Kind.Enum != nullptr);
    CHECK(Kind.Enum->Name == "ESavedSize");
    CHECK(Kind.Enum->Names == TArray<FString>{"Small", "Medium", "VeryLarge"});
    CHECK(Kind.Enum->DisplayNames[2] == "Very Large");
    CHECK(Kind.Enum->Values[2] == 7);

    FSavedThing Value;
    Value.Kind = ESavedSize::VeryLarge;
    CHECK(FPropertyText::Write(Thing, &Value) == "Kind = \"VeryLarge\"\n");
    FSavedThing Read;
    REQUIRE(FPropertyText::Read(Thing, &Read, "Kind = \"Medium\"").IsOk());
    CHECK(Read.Kind == ESavedSize::Medium);
    REQUIRE(FPropertyText::Read(Thing, &Read, "Kind = 7").IsOk());
    CHECK(Read.Kind == ESavedSize::VeryLarge);
    CHECK(FPropertyText::Read(Thing, &Read, "Kind = \"Huge\"").GetError().Message.Contains("Small, Medium, VeryLarge"));
}

TEST_CASE("Property text reads tables, old names and partial values, and names the bad key")
{
    const FStructInfo& Thing = FReflection::GetStruct<FSavedThing>();
    const FStringView Document = "Title = \"not a table\"\n"
                                 "[Thing]\n"
                                 "Count = 7\n"
                                 "Unknown = 1\n"
                                 "Size = [4, 5]\n"
                                 "Place.Location = [1, 2, 3]\n"
                                 "[Other]\n"
                                 "Speed = \"fast\"\n";
    FSavedThing Value;
    Value.Label = "Kept";
    REQUIRE(FPropertyText::Read(Thing, &Value, Document, "Thing").IsOk());
    CHECK(Value.Amount == 7);
    CHECK(Value.Size == FVector2{4.0f, 5.0f});
    CHECK(Value.Place.Location == FVector{1.0f, 2.0f, 3.0f});
    CHECK(Value.Label == "Kept");

    const TResult<void> Wrong = FPropertyText::Read(Thing, &Value, Document, "Other");
    REQUIRE(Wrong.IsError());
    CHECK(Wrong.GetError().Message.Contains("Speed"));
    CHECK(FPropertyText::Read(Thing, &Value, Document, "Missing").IsError());
    CHECK(FPropertyText::Read(Thing, &Value, "Speed = [").IsError());
    CHECK(FPropertyText::Read(Thing, &Value, "Place.Location = [1, 2]").GetError().Message.Contains("Place.Location"));
    CHECK(FPropertyText::Read(Thing, &Value, "Amount = 3000000000").IsError());
    CHECK(FPropertyText::Read(Thing, &Value, "Tint = \"#12345\"").IsError());

    const TResult<TArray<FString>> Tables = FPropertyText::GetTableNames(Document);
    REQUIRE(Tables.IsOk());
    REQUIRE(Tables->Num() == 2);
    CHECK((*Tables)[0] == "Other");
    CHECK((*Tables)[1] == "Thing");
}
