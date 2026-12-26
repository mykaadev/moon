#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "PropertyTextTestTypes.h"

#include <doctest/doctest.h>

#include <cstring>

// Helpers for the tests in this file
class LPropertyTextTestLibrary final
{
public: // Functions
    LPropertyTextTestLibrary() = delete;

    /** Each property of A equals that of B */
    [[nodiscard]] static bool AreAllEqual(const FSavedThing& A, const FSavedThing& B)
    {
        for (const FPropertyInfo& Property : LReflectionLibrary::GetStruct<FSavedThing>().Properties)
        {
            if (!LReflectionLibrary::IsEqual(Property, &A, &B))
            {
                return false;
            }
        }
        return true;
    }
};

TEST_CASE("Property text writes only the values that differ from the defaults, in order")
{
    const FStructInfo& Thing = LReflectionLibrary::GetStruct<FSavedThing>();
    FSavedThing Value;
    CHECK(LPropertyTextLibrary::Write(Thing, &Value).IsEmpty());

    Value.bVisible = false;
    Value.Speed = 0.1f;
    Value.Label = "A \"quoted\"\tname\\";
    Value.Tint = FColor(255, 128, 0, 64);
    Value.Place.Location = FVector(1.0f, -2.5f, 1.0e20f);
    Value.Age = 9.0f;
    Value.Score = 40;
    CHECK(LPropertyTextLibrary::Write(Thing, &Value)
        == "bVisible = false\n"
           "Speed = 0.1\n"
           "Label = \"A \\\"quoted\\\"\\tname\\\\\"\n"
           "Tint = \"#FF800040\"\n"
           "Place.Location = [1.0, -2.5, 1e+20]\n");
    CHECK(LPropertyTextLibrary::Write(Thing, &Value, true).EndsWith("Score = 40\n"));
}

TEST_CASE("Property text reads back to the same values, and writes the same text again")
{
    const FStructInfo& Thing = LReflectionLibrary::GetStruct<FSavedThing>();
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
        const FString Text = LPropertyTextLibrary::Write(Thing, &Value, bForSaveGame);
        FSavedThing Read;
        REQUIRE(LPropertyTextLibrary::Read(Thing, &Read, Text).IsOk());
        CHECK(LPropertyTextLibrary::Write(Thing, &Read, bForSaveGame) == Text);
        CHECK(Read.Score == (bForSaveGame ? 3 : 0));
        Read.Score = Value.Score;
        CHECK(LPropertyTextTestLibrary::AreAllEqual(Read, Value));
    }
}

TEST_CASE("Property text reads back floats that a double would round twice, and single values")
{
    // 7.038531e-26 is a float's shortest text that a double reads as its neighbor
    const FStructInfo& Thing = LReflectionLibrary::GetStruct<FSavedThing>();
    uint32 Bits = 0x15AE43FDu;
    float Tricky = 0.0f;
    std::memcpy(&Tricky, &Bits, sizeof(Tricky));
    FSavedThing Value;
    Value.Speed = Tricky;
    Value.Place.Location = FVector(Tricky, -Tricky, 0.0f);
    FSavedThing Read;
    REQUIRE(LPropertyTextLibrary::Read(Thing, &Read, LPropertyTextLibrary::Write(Thing, &Value)).IsOk());
    std::memcpy(&Bits, &Read.Speed, sizeof(Bits));
    CHECK(Bits == 0x15AE43FDu);
    CHECK(Read.Place.Location == Value.Place.Location);

    const FPropertyInfo& Size = Thing.Properties[4];
    REQUIRE(LPropertyTextLibrary::ReadValue(Size, &Read.Size, "[3, 4.5]").IsOk());
    CHECK(Read.Size == FVector2(3.0f, 4.5f));
    CHECK(LPropertyTextLibrary::ReadValue(Size, &Read.Size, "[1, \"x\"]").IsError());
    CHECK(Read.Size == FVector2(3.0f, 4.5f));
    CHECK(LPropertyTextLibrary::ReadValue(Size, &Read.Size, "[1, 2]\nSpeed = 3").IsError());
    REQUIRE(LPropertyTextLibrary::ReadValue(Thing.Properties[6], &Read.Place, "{ Location = [5, 6, 7] }").IsOk());
    CHECK(Read.Place.Location == FVector(5.0f, 6.0f, 7.0f));
    CHECK(LPropertyTextLibrary::WriteValue(Size, &Read.Size) == "[3.0, 4.5]");
}

TEST_CASE("Enums are properties that save by the name of their value")
{
    const FStructInfo& Thing = LReflectionLibrary::GetStruct<FSavedThing>();
    const FPropertyInfo& Type = Thing.Properties[Thing.Properties.Num() - 1];
    REQUIRE(Type.Type == EPropertyType::Enum);
    REQUIRE(Type.Enum != nullptr);
    CHECK(Type.Enum->Name == "ESavedSize");
    CHECK(Type.Enum->Names == TArray<FString>{"Small", "Medium", "VeryLarge"});
    CHECK(Type.Enum->DisplayNames[2] == "Very Large");
    CHECK(Type.Enum->Values[2] == 7);

    FSavedThing Value;
    Value.Type = ESavedSize::VeryLarge;
    CHECK(LPropertyTextLibrary::Write(Thing, &Value) == "Type = \"VeryLarge\"\n");
    FSavedThing Read;
    REQUIRE(LPropertyTextLibrary::Read(Thing, &Read, "Type = \"Medium\"").IsOk());
    CHECK(Read.Type == ESavedSize::Medium);
    REQUIRE(LPropertyTextLibrary::Read(Thing, &Read, "Type = 7").IsOk());
    CHECK(Read.Type == ESavedSize::VeryLarge);
    CHECK(LPropertyTextLibrary::Read(Thing, &Read, "Type = \"Huge\"").GetError().Message.Contains("Small, Medium, VeryLarge"));
}

TEST_CASE("Property text reads tables, old names and partial values, and names the bad key")
{
    const FStructInfo& Thing = LReflectionLibrary::GetStruct<FSavedThing>();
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
    REQUIRE(LPropertyTextLibrary::Read(Thing, &Value, Document, "Thing").IsOk());
    CHECK(Value.Amount == 7);
    CHECK(Value.Size == FVector2(4.0f, 5.0f));
    CHECK(Value.Place.Location == FVector(1.0f, 2.0f, 3.0f));
    CHECK(Value.Label == "Kept");

    const TResult<void> Wrong = LPropertyTextLibrary::Read(Thing, &Value, Document, "Other");
    REQUIRE(Wrong.IsError());
    CHECK(Wrong.GetError().Message.Contains("Speed"));
    CHECK(LPropertyTextLibrary::Read(Thing, &Value, Document, "Missing").IsError());
    CHECK(LPropertyTextLibrary::Read(Thing, &Value, "Speed = [").IsError());
    CHECK(LPropertyTextLibrary::Read(Thing, &Value, "Place.Location = [1, 2]").GetError().Message.Contains("Place.Location"));
    CHECK(LPropertyTextLibrary::Read(Thing, &Value, "Amount = 3000000000").IsError());
    CHECK(LPropertyTextLibrary::Read(Thing, &Value, "Tint = \"#12345\"").IsError());

    const TResult<TArray<FString>> Tables = LPropertyTextLibrary::GetTableNames(Document);
    REQUIRE(Tables.IsOk());
    REQUIRE(Tables->Num() == 2);
    CHECK((*Tables)[0] == "Other");
    CHECK((*Tables)[1] == "Thing");
}

TEST_CASE("Lists of values are arrays, and lists of structs arrays of tables after the table's own keys")
{
    const FStructInfo& Route = LReflectionLibrary::GetStruct<FSavedRoute>();
    FSavedRoute Value;
    CHECK(LPropertyTextLibrary::Write(Route, &Value).IsEmpty());

    Value.Points = {FVector(1.0f, 2.0f, 3.0f), FVector(4.0f, 5.0f, 6.0f)};
    Value.Stops.SetNum(2);
    Value.Stops[0].Wait = 4.0f;
    Value.Stops[1].Name = "Base";
    Value.Stops[1].Place.Location = FVector(0.0f, 0.0f, 9.0f);
    Value.Speed = 2.0f;
    Value.Weights.Clear();
    CHECK(LPropertyTextLibrary::Write(Route, &Value, false, "Components.Route")
        == "Speed = 2.0\n"
           "Points = [[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]]\n"
           "Weights = []\n"
           "\n[[Components.Route.Stops]]\n"
           "Wait = 4.0\n"
           "\n[[Components.Route.Stops]]\n"
           "Name = \"Base\"\n"
           "Place.Location = [0.0, 0.0, 9.0]\n");

    // Read back under its table, between other tables, then written the same again
    const FString Document = FString::Format("[Components.Route]\n{}\n[Components.Other]\nSpeed = 5.0\n", LPropertyTextLibrary::Write(Route, &Value, false, "Components.Route"));
    FSavedRoute Read;
    REQUIRE(LPropertyTextLibrary::Read(Route, &Read, Document, "Components.Route").IsOk());
    CHECK(LPropertyTextLibrary::Write(Route, &Read, false, "Components.Route") == LPropertyTextLibrary::Write(Route, &Value, false, "Components.Route"));
    CHECK(Read.Stops[1].Wait == 1.0f);
    CHECK(Read.Weights.IsEmpty());
}

TEST_CASE("Reading a list replaces the object's list, and a missing list keeps it")
{
    const FStructInfo& Route = LReflectionLibrary::GetStruct<FSavedRoute>();
    FSavedRoute Value;
    Value.Stops.SetNum(5);
    Value.Stops[0].Wait = 8.0f;
    REQUIRE(LPropertyTextLibrary::Read(Route, &Value, "Speed = 3.0").IsOk());
    CHECK(Value.Stops.Num() == 5);

    REQUIRE(LPropertyTextLibrary::Read(Route, &Value, "[[Stops]]\nName = \"Only\"\n").IsOk());
    REQUIRE(Value.Stops.Num() == 1);
    CHECK(Value.Stops[0].Name == "Only");
    CHECK(Value.Stops[0].Wait == 1.0f);

    // A list is one value too, as a command sets it
    const FPropertyInfo& Stops = Route.Properties[2];
    REQUIRE(LPropertyTextLibrary::ReadValue(Stops, &Value.Stops, "[{ Wait = 2.0 }, {}, { Place = { Location = [1, 2, 3] } }]").IsOk());
    REQUIRE(Value.Stops.Num() == 3);
    CHECK(LPropertyTextLibrary::WriteValue(Stops, &Value.Stops) == "[{ Wait = 2.0 }, {}, { Place = { Location = [1.0, 2.0, 3.0] } }]");
    CHECK(LPropertyTextLibrary::ReadValue(Route.Properties[1], &Value.Points, "[[1, 2]]").GetError().Message.Contains("Points[0]"));
}

TEST_CASE("Property text names the keys a type does not have, inside structs and list elements too")
{
    const FStructInfo& Route = LReflectionLibrary::GetStruct<FSavedRoute>();
    FSavedRoute Value;
    TArray<FString> Unknown;
    REQUIRE(LPropertyTextLibrary::Read(Route, &Value,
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

TEST_CASE("A struct in a list on one line keeps values that are its type's defaults, but not its owner's")
{
    const FPropertyInfo& Stops = LReflectionLibrary::GetStruct<FSavedHighRoute>().Properties[0];
    FSavedHighRoute Route;
    Route.Stops.SetNum(1);
    Route.Stops[0].Place.Location = FVector(0.0f, 0.0f, 0.0f);
    const FString Text = LPropertyTextLibrary::WriteValue(Stops, &Route.Stops);
    CHECK(Text == "[{ Place = { Location = [0.0, 0.0, 0.0] } }]");
    FSavedHighRoute Read;
    REQUIRE(LPropertyTextLibrary::ReadValue(Stops, &Read.Stops, Text).IsOk());
    CHECK(Read.Stops[0].Place.Location == FVector(0.0f, 0.0f, 0.0f));
}
