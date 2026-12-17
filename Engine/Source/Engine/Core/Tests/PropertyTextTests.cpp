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
    FVector Location;

    MPROPERTY(EditAnywhere)
    FQuat Rotation;
};

// A type with each type of value that the text holds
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
    FVector2 Size = FVector2(100.0f, 100.0f);

    MPROPERTY(EditAnywhere)
    FColor Tint = FColor(255, 255, 255, 255);

    MPROPERTY(EditAnywhere)
    FSavedPlace Place;

    MPROPERTY(VisibleAnywhere, Transient)
    float Age = 0.0f;

    MPROPERTY(SaveGame)
    int32 Score = 0;

    MPROPERTY(EditAnywhere)
    ESavedSize Type = ESavedSize::Small;
};

// Helpers for the tests in this file
class FPropertyTextTest final
{
public: // Functions
    FPropertyTextTest() = delete;

    /** Each property of A equals that of B */
    [[nodiscard]] static bool AreAllEqual(const FSavedThing& A, const FSavedThing& B)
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
};

TEST_CASE("Property text writes only the values that differ from the defaults, in order")
{
    const FStructInfo& Thing = FReflection::GetStruct<FSavedThing>();
    FSavedThing Value;
    CHECK(FPropertyText::Write(Thing, &Value).IsEmpty());

    Value.bVisible = false;
    Value.Speed = 0.1f;
    Value.Label = "A \"quoted\"\tname\\";
    Value.Tint = FColor(255, 128, 0, 64);
    Value.Place.Location = FVector(1.0f, -2.5f, 1.0e20f);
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
    Value.Size = FVector2(0.0f, -0.0f);
    Value.Tint = FColor(1, 2, 3, 4);
    Value.Place.Location = FVector(1.0e-30f, 3.4e38f, -7.0f);
    Value.Place.Rotation = FQuat(0.1f, 0.2f, 0.3f, 0.927362f);
    Value.Score = 3;

    for (const bool bForSaveGame : {false, true})
    {
        const FString Text = FPropertyText::Write(Thing, &Value, bForSaveGame);
        FSavedThing Read;
        REQUIRE(FPropertyText::Read(Thing, &Read, Text).IsOk());
        CHECK(FPropertyText::Write(Thing, &Read, bForSaveGame) == Text);
        CHECK(Read.Score == (bForSaveGame ? 3 : 0));
        Read.Score = Value.Score;
        CHECK(FPropertyTextTest::AreAllEqual(Read, Value));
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
    Value.Place.Location = FVector(Tricky, -Tricky, 0.0f);
    FSavedThing Read;
    REQUIRE(FPropertyText::Read(Thing, &Read, FPropertyText::Write(Thing, &Value)).IsOk());
    std::memcpy(&Bits, &Read.Speed, sizeof(Bits));
    CHECK(Bits == 0x15AE43FDu);
    CHECK(Read.Place.Location == Value.Place.Location);

    const FPropertyInfo& Size = Thing.Properties[4];
    REQUIRE(FPropertyText::ReadValue(Size, &Read.Size, "[3, 4.5]").IsOk());
    CHECK(Read.Size == FVector2(3.0f, 4.5f));
    CHECK(FPropertyText::ReadValue(Size, &Read.Size, "[1, \"x\"]").IsError());
    CHECK(Read.Size == FVector2(3.0f, 4.5f));
    CHECK(FPropertyText::ReadValue(Size, &Read.Size, "[1, 2]\nSpeed = 3").IsError());
    REQUIRE(FPropertyText::ReadValue(Thing.Properties[6], &Read.Place, "{ Location = [5, 6, 7] }").IsOk());
    CHECK(Read.Place.Location == FVector(5.0f, 6.0f, 7.0f));
    CHECK(FPropertyText::WriteValue(Size, &Read.Size) == "[3.0, 4.5]");
}

TEST_CASE("Enums are properties that save by the name of their value")
{
    const FStructInfo& Thing = FReflection::GetStruct<FSavedThing>();
    const FPropertyInfo& Type = Thing.Properties[Thing.Properties.Num() - 1];
    REQUIRE(Type.Type == EPropertyType::Enum);
    REQUIRE(Type.Enum != nullptr);
    CHECK(Type.Enum->Name == "ESavedSize");
    CHECK(Type.Enum->Names == TArray<FString>{"Small", "Medium", "VeryLarge"});
    CHECK(Type.Enum->DisplayNames[2] == "Very Large");
    CHECK(Type.Enum->Values[2] == 7);

    FSavedThing Value;
    Value.Type = ESavedSize::VeryLarge;
    CHECK(FPropertyText::Write(Thing, &Value) == "Type = \"VeryLarge\"\n");
    FSavedThing Read;
    REQUIRE(FPropertyText::Read(Thing, &Read, "Type = \"Medium\"").IsOk());
    CHECK(Read.Type == ESavedSize::Medium);
    REQUIRE(FPropertyText::Read(Thing, &Read, "Type = 7").IsOk());
    CHECK(Read.Type == ESavedSize::VeryLarge);
    CHECK(FPropertyText::Read(Thing, &Read, "Type = \"Huge\"").GetError().Message.Contains("Small, Medium, VeryLarge"));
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
    CHECK(Value.Size == FVector2(4.0f, 5.0f));
    CHECK(Value.Place.Location == FVector(1.0f, 2.0f, 3.0f));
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

// A stop on a route, an element of FSavedRoute's list of structs
struct FSavedStop final
{
    MPROPERTY(EditAnywhere)
    FString Name = "Stop";

    MPROPERTY(EditAnywhere)
    float Wait = 1.0f;

    MPROPERTY(EditAnywhere)
    FSavedPlace Place;
};

// A type with lists of values and of structs
struct FSavedRoute final
{
    MPROPERTY(EditAnywhere)
    float Speed = 1.0f;

    MPROPERTY(EditAnywhere)
    TArray<FVector> Points;

    MPROPERTY(EditAnywhere)
    TArray<FSavedStop> Stops;

    MPROPERTY(EditAnywhere)
    TArray<int32> Weights = {1, 2};
};

TEST_CASE("Lists of values are arrays, and lists of structs arrays of tables after the table's own keys")
{
    const FStructInfo& Route = FReflection::GetStruct<FSavedRoute>();
    FSavedRoute Value;
    CHECK(FPropertyText::Write(Route, &Value).IsEmpty());

    Value.Points = {FVector(1.0f, 2.0f, 3.0f), FVector(4.0f, 5.0f, 6.0f)};
    Value.Stops.SetNum(2);
    Value.Stops[0].Wait = 4.0f;
    Value.Stops[1].Name = "Base";
    Value.Stops[1].Place.Location = FVector(0.0f, 0.0f, 9.0f);
    Value.Speed = 2.0f;
    Value.Weights.Clear();
    CHECK(FPropertyText::Write(Route, &Value, false, "Components.Route")
        == "Speed = 2.0\n"
           "Points = [[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]]\n"
           "Weights = []\n"
           "\n[[Components.Route.Stops]]\n"
           "Wait = 4.0\n"
           "\n[[Components.Route.Stops]]\n"
           "Name = \"Base\"\n"
           "Place.Location = [0.0, 0.0, 9.0]\n");

    // Read back under its table, between other tables, then written the same again
    const FString Document = FString::Format("[Components.Route]\n{}\n[Components.Other]\nSpeed = 5.0\n", FPropertyText::Write(Route, &Value, false, "Components.Route"));
    FSavedRoute Read;
    REQUIRE(FPropertyText::Read(Route, &Read, Document, "Components.Route").IsOk());
    CHECK(FPropertyText::Write(Route, &Read, false, "Components.Route") == FPropertyText::Write(Route, &Value, false, "Components.Route"));
    CHECK(Read.Stops[1].Wait == 1.0f);
    CHECK(Read.Weights.IsEmpty());
}

TEST_CASE("Reading a list replaces the object's list, and a missing list keeps it")
{
    const FStructInfo& Route = FReflection::GetStruct<FSavedRoute>();
    FSavedRoute Value;
    Value.Stops.SetNum(5);
    Value.Stops[0].Wait = 8.0f;
    REQUIRE(FPropertyText::Read(Route, &Value, "Speed = 3.0").IsOk());
    CHECK(Value.Stops.Num() == 5);

    REQUIRE(FPropertyText::Read(Route, &Value, "[[Stops]]\nName = \"Only\"\n").IsOk());
    REQUIRE(Value.Stops.Num() == 1);
    CHECK(Value.Stops[0].Name == "Only");
    CHECK(Value.Stops[0].Wait == 1.0f);

    // A list is one value too, as a command sets it
    const FPropertyInfo& Stops = Route.Properties[2];
    REQUIRE(FPropertyText::ReadValue(Stops, &Value.Stops, "[{ Wait = 2.0 }, {}, { Place = { Location = [1, 2, 3] } }]").IsOk());
    REQUIRE(Value.Stops.Num() == 3);
    CHECK(FPropertyText::WriteValue(Stops, &Value.Stops) == "[{ Wait = 2.0 }, {}, { Place = { Location = [1.0, 2.0, 3.0] } }]");
    CHECK(FPropertyText::ReadValue(Route.Properties[1], &Value.Points, "[[1, 2]]").GetError().Message.Contains("Points[0]"));
}

TEST_CASE("Property text names the keys a type does not have, inside structs and list elements too")
{
    const FStructInfo& Route = FReflection::GetStruct<FSavedRoute>();
    FSavedRoute Value;
    TArray<FString> Unknown;
    REQUIRE(FPropertyText::Read(Route, &Value,
        "Sped = 2.0\n"
        "[[Stops]]\n"
        "Name = \"A\"\n"
        "[[Stops]]\n"
        "Wiat = 3.0\n"
        "Place.Locaton = [1, 2, 3]\n",
        "", &Unknown)
            .IsOk());
    Unknown.Sort();
    CHECK(Unknown == TArray<FString>{"Sped", "Stops[1].Place.Locaton", "Stops[1].Wiat"});
    CHECK(Value.Stops.Num() == 2);
}
