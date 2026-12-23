#include "Commands/AuthoringCommandsTypes.h"
#include "Commands/Library/FWorldCommands.h"
#include "Properties/Library/FPropertyChanges.h"
#include "PropertyChangesTestTypes.h"
#include "Reflection/Library/FReflection.h"

#include <doctest/doctest.h>

// The property at Path of Values
static FPropertyTarget FindValue(FChangesTestValues& Values, FStringView Path)
{
    const TResult<FPropertyTarget> Target = FWorldCommands::FindProperty(FReflection::GetStruct<FChangesTestValues>(), &Values, Path);
    REQUIRE(Target.IsOk());
    return *Target;
}

TEST_CASE("Only the values that differ between objects are mixed, each by its whole path")
{
    FChangesTestValues Shown;
    FChangesTestValues Same;
    FChangesTestValues Other;
    FChangesTestValues Another;
    Other.Place.Size = 2.0f;
    Another.Place.Size = 3.0f;
    Another.Numbers = {1};
    const FStructInfo& Struct = FReflection::GetStruct<FChangesTestValues>();
    CHECK(FPropertyChanges::FindMixed(Struct, &Shown, {}).IsEmpty());
    const void* const Equal[] = {&Same};
    CHECK(FPropertyChanges::FindMixed(Struct, &Shown, Equal).IsEmpty());
    const void* const Others[] = {&Same, &Other, &Another};
    const TArray<FString> Expected = {"Place.Size", "Numbers"};
    CHECK(FPropertyChanges::FindMixed(Struct, &Shown, Others) == Expected);
}

TEST_CASE("A change of one number of a value leaves the other numbers of the other objects alone")
{
    FChangesTestValues Shown;
    FChangesTestValues Other;
    Shown.Place.Location = FVector(1.0f, 2.0f, 3.0f);
    Other.Place.Location = FVector(7.0f, 8.0f, 9.0f);
    FPropertyChange Change;
    Change.Path = "Place.Location";
    Change.Before = FPropertyChanges::GetNumbers(FindValue(Shown, Change.Path));
    Shown.Place.Location.X = 5.0f;
    FPropertyChanges::Copy(Change, FindValue(Shown, Change.Path), FindValue(Other, Change.Path));
    CHECK(Other.Place.Location == FVector(5.0f, 8.0f, 9.0f));
}

TEST_CASE("A number that Enter set goes to the other objects also when it stayed the same")
{
    FChangesTestValues Shown;
    FChangesTestValues Other;
    Shown.Place.Location = FVector(1.0f, 2.0f, 3.0f);
    Other.Place.Location = FVector(7.0f, 8.0f, 9.0f);
    FPropertyChange Change;
    Change.Path = "Place.Location";
    Change.Before = FPropertyChanges::GetNumbers(FindValue(Shown, Change.Path));
    FPropertyChanges::Copy(Change, FindValue(Shown, Change.Path), FindValue(Other, Change.Path));
    CHECK(Other.Place.Location == FVector(7.0f, 8.0f, 9.0f));
    Change.EnteredNumber = 1;
    FPropertyChanges::Copy(Change, FindValue(Shown, Change.Path), FindValue(Other, Change.Path));
    CHECK(Other.Place.Location == FVector(7.0f, 2.0f, 9.0f));
}

TEST_CASE("A change of a text or a list goes to the other objects whole")
{
    FChangesTestValues Shown;
    FChangesTestValues Other;
    Shown.Title = "New";
    Shown.Numbers = {1, 2};
    Other.Numbers = {4};
    for (const FStringView Path : {FStringView("Title"), FStringView("Numbers")})
    {
        FPropertyChange Change;
        Change.Path = FString(Path);
        CHECK(FPropertyChanges::GetNumbers(FindValue(Shown, Path)).IsEmpty());
        FPropertyChanges::Copy(Change, FindValue(Shown, Path), FindValue(Other, Path));
    }
    CHECK(Other.Title == Shown.Title);
    CHECK(Other.Numbers == Shown.Numbers);
}

TEST_CASE("A path that leads nowhere is an error")
{
    FChangesTestValues Values;
    const FStructInfo& Struct = FReflection::GetStruct<FChangesTestValues>();
    CHECK(FWorldCommands::FindProperty(Struct, &Values, "Place.Missing").IsError());
    CHECK(FWorldCommands::FindProperty(Struct, &Values, "Title.Size").IsError());
    CHECK(FWorldCommands::FindProperty(Struct, &Values, "Numbers[0]").IsError());
}
