#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Core/Reflection/Libraries/LPropertyPathsLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "EditorFramework/Properties/Libraries/LPropertyChangesLibrary.h"
#include "EditorFramework/Properties/Objects/MMixedValues.h"
#include "PropertyChangesTestTypes.h"

#include <doctest/doctest.h>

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
