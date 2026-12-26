#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Core/Reflection/Libraries/LPropertyPathsLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "EditorFramework/Properties/Libraries/LPropertyChangesLibrary.h"
#include "EditorFramework/Properties/Objects/MMixedValues.h"
#include "PropertyChangesTestTypes.h"

#include <doctest/doctest.h>

// The property at Path of Values
static FPropertyTarget FindValue(FChangesTestValues& Values, FStringView Path)
{
    const TResult<FPropertyTarget> Target = LPropertyPathsLibrary::Find(LReflectionLibrary::GetStruct<FChangesTestValues>(), &Values, Path);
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
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<FChangesTestValues>();
    CHECK(LPropertyChangesLibrary::FindMixed(Struct, &Shown, {}).IsEmpty());
    const void* const Equal[] = {&Same};
    CHECK(LPropertyChangesLibrary::FindMixed(Struct, &Shown, Equal).IsEmpty());
    const void* const Others[] = {&Same, &Other, &Another};
    const TArray<FString> Expected = {"Place.Size", "Numbers"};
    CHECK(LPropertyChangesLibrary::FindMixed(Struct, &Shown, Others) == Expected);
}

TEST_CASE("A change of one number of a value leaves the other numbers of the other objects alone")
{
    FChangesTestValues Shown;
    FChangesTestValues Other;
    Shown.Place.Location = FVector(1.0f, 2.0f, 3.0f);
    Other.Place.Location = FVector(7.0f, 8.0f, 9.0f);
    FPropertyChange Change;
    Change.Path = "Place.Location";
    Change.Before = LPropertyChangesLibrary::GetNumbers(FindValue(Shown, Change.Path));
    Shown.Place.Location.X = 5.0f;
    LPropertyChangesLibrary::Copy(Change, FindValue(Shown, Change.Path), FindValue(Other, Change.Path));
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
    Change.Before = LPropertyChangesLibrary::GetNumbers(FindValue(Shown, Change.Path));
    LPropertyChangesLibrary::Copy(Change, FindValue(Shown, Change.Path), FindValue(Other, Change.Path));
    CHECK(Other.Place.Location == FVector(7.0f, 8.0f, 9.0f));
    Change.EnteredNumber = 1;
    LPropertyChangesLibrary::Copy(Change, FindValue(Shown, Change.Path), FindValue(Other, Change.Path));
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
        CHECK(LPropertyChangesLibrary::GetNumbers(FindValue(Shown, Path)).IsEmpty());
        LPropertyChangesLibrary::Copy(Change, FindValue(Shown, Path), FindValue(Other, Path));
    }
    CHECK(Other.Title == Shown.Title);
    CHECK(Other.Numbers == Shown.Numbers);
}

// Whether an object of Others has another value at Path than Shown, asked of each of them
static bool DiffersInAny(FChangesTestValues& Shown, TArrayView<FChangesTestValues> Others, FStringView Path)
{
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<FChangesTestValues>();
    const TResult<FPropertyTarget> Own = LPropertyPathsLibrary::Find(Struct, &Shown, Path);
    bool bDiffers = false;
    for (FChangesTestValues& Other : Others)
    {
        const TResult<FPropertyTarget> Theirs = LPropertyPathsLibrary::Find(Struct, &Other, Path);
        bDiffers = bDiffers || (Own.IsOk() && Theirs.IsOk() && LPropertyChangesLibrary::IsMixed(*Own->Property, Own->Object, Theirs->Object));
    }
    return bDiffers;
}

TEST_CASE("The mixed values found at once are those that each object has another value for, in lists and types too")
{
    FChangesTestBall Heavy;
    Heavy.Weight = 9;
    TArray<FChangesTestValues> Objects;
    Objects.SetNum(7);
    Objects[1].Place.Size = 2.0f;
    Objects[1].Numbers = {1, 2};
    Objects[2].Numbers = {1, 3};
    Objects[2].Shape = FChangesTestBall();
    Objects[2].Shapes.Add(FChangesTestBall());
    Objects[3].Shape = Heavy;
    Objects[3].Shapes.Add(Heavy);
    Objects[3].Shapes.Add(FChangesTestWall());
    Objects[4].Shape = FChangesTestWall();
    Objects[4].Shapes.Add(FChangesTestWall());
    Objects[4].Feel = EChangesTestFeel::Soft;
    Objects[5] = Objects[3];
    Objects[5].Title = "Other";
    Objects[6] = Objects[2];
    const FStringView Paths[] = {"Title", "Place.Location", "Place.Size", "Numbers", "Numbers[0]", "Numbers[1]", "Numbers[7]", "Shape", "Shape.Size",
        "Shape.Weight", "Shapes", "Shapes[0]", "Shapes[0].Size", "Shapes[0].Weight", "Shapes[1]", "Shapes[1].Size", "Feel", "Missing", "Place.Missing"};
    for (int32 First = 0; First < Objects.Num(); ++First)
    {
        for (int32 Count = 0; First + Count < Objects.Num(); ++Count)
        {
            const TArrayView<FChangesTestValues> Others(Objects.GetData() + First + 1, Count);
            MMixedValues Mixed(LReflectionLibrary::GetStruct<FChangesTestValues>(), &Objects[First], [Others]()
            {
                TArray<const void*> Found;
                for (const FChangesTestValues& Other : Others)
                {
                    Found.Add(&Other);
                }
                return Found;
            });
            for (const FStringView Path : Paths)
            {
                CAPTURE(First);
                CAPTURE(Count);
                CAPTURE(FString(Path).GetCStr());
                CHECK(Mixed.Contains(Path) == DiffersInAny(Objects[First], Others, Path));
            }
        }
    }
}

TEST_CASE("The mixed values are found at the first question, and again after a change")
{
    FChangesTestValues Shown;
    FChangesTestValues Other;
    int32 Finds = 0;
    MMixedValues Mixed(LReflectionLibrary::GetStruct<FChangesTestValues>(), &Shown, [&Finds, &Other]()
    {
        ++Finds;
        TArray<const void*> Found;
        Found.Add(&Other);
        return Found;
    });
    CHECK(Finds == 0);
    CHECK_FALSE(Mixed.Contains("Title"));
    CHECK_FALSE(Mixed.Contains("Place.Size"));
    CHECK(Finds == 1);
    Shown.Title = "New";
    Mixed.Forget();
    CHECK(Mixed.Contains("Title"));
    CHECK(Finds == 2);
}

TEST_CASE("The grid shows Multiple Values also for a value in an opened list, until it is clicked")
{
    FChangesTestValues Shown;
    FChangesTestValues Other;
    Shown.Numbers = {1, 2};
    Other.Numbers = {1, 3};
    TArray<FString> Revealed = {"Values.Numbers"};
    FPropertyGridContext Context;
    const auto FindOthers = [&Other]()
    {
        TArray<const void*> Found;
        Found.Add(&Other);
        return Found;
    };
    MMixedValues::SetHooks(
        Context, MakeShared<MMixedValues>(LReflectionLibrary::GetStruct<FChangesTestValues>(), &Shown, FindOthers), "Values", Revealed);
    CHECK_FALSE(Context.IsMixed("Numbers"));
    CHECK(Context.IsRevealedMixed("Numbers"));
    CHECK_FALSE(Context.IsMixed("Numbers[0]"));
    CHECK(Context.IsMixed("Numbers[1]"));
    CHECK_FALSE(Context.IsRevealedMixed("Numbers[1]"));
    Context.OnRevealMixed("Numbers[1]");
    CHECK_FALSE(Context.IsMixed("Numbers[1]"));
    CHECK(Context.IsRevealedMixed("Numbers[1]"));
    CHECK(Revealed == TArray<FString>{"Values.Numbers", "Values.Numbers[1]"});
}

TEST_CASE("A change is kept once for each path, and a reset without the numbers from before")
{
    FChangesTestValues Shown;
    Shown.Place.Location = FVector(1.0f, 2.0f, 3.0f);
    TArray<FPropertyChange> Changes;
    FPropertyEdit Edit("Place.Location");
    Edit.EnteredNumber = 1;
    LPropertyChangesLibrary::Keep(Changes, "Transform.Place.Location", Edit, FindValue(Shown, Edit.Path));
    Shown.Place.Location.X = 5.0f;
    LPropertyChangesLibrary::Keep(Changes, "Transform.Place.Location", FPropertyEdit(Edit.Path), FindValue(Shown, Edit.Path));
    REQUIRE(Changes.Num() == 1);
    CHECK(Changes[0].Path == "Transform.Place.Location");
    CHECK(Changes[0].Before == TArray<float>{1.0f, 2.0f, 3.0f});
    CHECK(Changes[0].EnteredNumber == 1);
    CHECK_FALSE(Changes[0].bReset);

    LPropertyChangesLibrary::Keep(Changes, "Place.Location", FPropertyEdit(Edit.Path, true), FindValue(Shown, Edit.Path));
    REQUIRE(Changes.Num() == 2);
    CHECK(Changes[1].bReset);
    CHECK(Changes[1].Before.IsEmpty());
}

TEST_CASE("A path that leads nowhere is an error")
{
    FChangesTestValues Values;
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<FChangesTestValues>();
    CHECK(LPropertyPathsLibrary::Find(Struct, &Values, "Place.Missing").IsError());
    CHECK(LPropertyPathsLibrary::Find(Struct, &Values, "Title.Size").IsError());
    CHECK(LPropertyPathsLibrary::Find(Struct, &Values, "Numbers[0]").IsError());
}
