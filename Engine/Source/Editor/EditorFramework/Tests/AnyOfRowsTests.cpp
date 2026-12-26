#include "Core/Modules/Registries/MKindRegistry.h"
#include "EditorFramework/Properties/Libraries/LPropertiesLibrary.h"
#include "PropertyChangesTestTypes.h"

#include <doctest/doctest.h>

// Values with shapes, and the rows that show them
class MShapesTest final
{
public: // Functions
    MShapesTest()
    {
        Kinds.Register<FChangesTestShape, FChangesTestBall>("Ball");
        Kinds.Register<FChangesTestShape, FChangesTestWall>("Wall");
    }

    /** The rows of the values */
    [[nodiscard]] TArray<FPropertyRowView> GetRows() { return LPropertiesLibrary::BuildRows("Test", LReflectionLibrary::GetStruct<FChangesTestValues>(), &Values, Context); }

    /** The row at Path, which must be there */
    [[nodiscard]] FPropertyRowView GetRow(FStringView Path)
    {
        const TArray<FPropertyRowView> Rows = GetRows();
        const FPropertyRowView* const Row = Rows.FindByPredicate([Path](const FPropertyRowView& Candidate)
        {
            return Candidate.Path == Path;
        });
        REQUIRE(Row != nullptr);
        return *Row;
    }

    /** True when there is a row at Path */
    [[nodiscard]] bool HasRow(FStringView Path)
    {
        return GetRows().ContainsByPredicate([Path](const FPropertyRowView& Row)
        {
            return Row.Path == Path;
        });
    }

    MKindRegistry Kinds;
    FChangesTestValues Values;
    FPropertyGridContext Context;

    /** The paths that OnBeforeEdit was told */
    TArray<FString> Edited;
    FPropertyEditFunction OnBeforeEdit = [this](const FPropertyEdit& Edit)
    {
        Edited.Add(Edit.Path);
    };
};

TEST_CASE("A value of any type has a menu of the types of its kind, and rows for the one that is picked")
{
    MShapesTest Test;
    CHECK(Test.GetRow("Shape").Type == EPropertyRow::AnyOf);
    CHECK_FALSE(Test.GetRow("Shape").bFolds);
    CHECK_FALSE(Test.HasRow("Shape.Size"));
    const FPropertyPickerView Picker = LPropertiesLibrary::DescribePicker(Test.GetRow("Shape"), Test.Context);
    CHECK(Picker.Label == "None");
    CHECK(Picker.Chosen == 0);

    // Those without a category first
    CHECK(Picker.Choices == TArray<FString>{"None", "Wall", "Ball"});
    CHECK(Picker.Groups == TArray<FString>{"", "", "Round"});
    CHECK(Picker.Tooltips[2] == "It rolls");

    CHECK(LPropertiesLibrary::Pick(Test.GetRow("Shape"), Test.Context, 2, Test.OnBeforeEdit));
    CHECK(Test.Edited == TArray<FString>{"Shape"});
    REQUIRE(Test.Values.Shape.Find<FChangesTestBall>() != nullptr);
    CHECK(Test.GetRow("Shape").bFolds);
    CHECK(Test.GetRow("Shape").bChanged);
    CHECK(Test.GetRow("Shape.Size").Depth == 1);
    CHECK_FALSE(LPropertiesLibrary::Pick(Test.GetRow("Shape"), Test.Context, 2, Test.OnBeforeEdit));

    // Another type keeps the size, which both have
    Test.Values.Shape.Find<FChangesTestBall>()->Size = 3.0f;
    CHECK(LPropertiesLibrary::Pick(Test.GetRow("Shape"), Test.Context, 1, Test.OnBeforeEdit));
    REQUIRE(Test.Values.Shape.Find<FChangesTestWall>() != nullptr);
    CHECK(Test.Values.Shape.Find<FChangesTestWall>()->Size == 3.0f);
    CHECK(Test.GetRow("Shape").Text == "Wall (Size 3.0)");
    CHECK(LPropertiesLibrary::Pick(Test.GetRow("Shape"), Test.Context, 0, Test.OnBeforeEdit));
    CHECK_FALSE(Test.Values.Shape.IsSet());
}
