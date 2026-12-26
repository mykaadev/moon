#include "Core/Modules/Registries/MKindRegistry.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "EditorFramework/Properties/Libraries/LPropertiesLibrary.h"
#include "EditorFramework/Properties/Libraries/LPropertyChangesLibrary.h"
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

TEST_CASE("A row whose value differs in others takes the choice that it already shows")
{
    MShapesTest Test;
    Test.Values.Shape = FChangesTestBall();
    Test.Values.Shape.Find<FChangesTestBall>()->Size = 3.0f;
    CHECK_FALSE(LPropertiesLibrary::Pick(Test.GetRow("Feel"), Test.Context, 1, Test.OnBeforeEdit));
    CHECK_FALSE(LPropertiesLibrary::Pick(Test.GetRow("Shape"), Test.Context, 2, Test.OnBeforeEdit));
    CHECK(Test.Edited.IsEmpty());

    // The change goes to the others, and the value that is there stays as it is
    Test.Context.IsRevealedMixed = [](FStringView Path)
    {
        return Path == "Feel" || Path == "Shape";
    };
    CHECK(LPropertiesLibrary::Pick(Test.GetRow("Feel"), Test.Context, 1, Test.OnBeforeEdit));
    CHECK(Test.Values.Feel == EChangesTestFeel::Hard);
    CHECK(LPropertiesLibrary::Pick(Test.GetRow("Shape"), Test.Context, 2, Test.OnBeforeEdit));
    REQUIRE(Test.Values.Shape.Find<FChangesTestBall>() != nullptr);
    CHECK(Test.Values.Shape.Find<FChangesTestBall>()->Size == 3.0f);
    CHECK(Test.Edited == TArray<FString>{"Feel", "Shape"});
}

TEST_CASE("A list of values of any type adds a picked type, and copies, pastes and moves its elements")
{
    MShapesTest Test;
    const FPropertyPickerView Types = LPropertiesLibrary::DescribeTypes(Test.GetRow("Shapes"));
    CHECK(Types.Choices == TArray<FString>{"Wall", "Ball"});
    CHECK(LPropertiesLibrary::AppendType(Test.GetRow("Shapes"), 1, Test.OnBeforeEdit));
    CHECK_FALSE(LPropertiesLibrary::AppendType(Test.GetRow("Shapes"), 2, Test.OnBeforeEdit));
    REQUIRE(Test.Values.Shapes.Num() == 1);
    Test.Values.Shapes[0].Find<FChangesTestBall>()->Weight = 9;
    CHECK(LPropertiesLibrary::DuplicateElement(Test.GetRow("Shapes[0]"), Test.OnBeforeEdit));
    REQUIRE(Test.Values.Shapes.Num() == 2);
    CHECK(Test.Values.Shapes[1] == Test.Values.Shapes[0]);
    Test.Values.Shapes[1].Find<FChangesTestBall>()->Weight = 5;
    CHECK(Test.Values.Shapes[0].Find<FChangesTestBall>()->Weight == 9);

    CHECK_FALSE(LPropertiesLibrary::CanPasteElement(Test.GetRow("Shapes[0]"), "{ Type = \"Cone\" }"));
    CHECK_FALSE(LPropertiesLibrary::CanPasteElement(Test.GetRow("Shapes[0]"), "some text"));
    CHECK(LPropertiesLibrary::PasteElement(Test.GetRow("Shapes[0]"), "{ Type = \"Wall\", Size = 2.0 }", Test.OnBeforeEdit));
    REQUIRE(Test.Values.Shapes.Num() == 3);
    CHECK(Test.Values.Shapes[1].Find<FChangesTestWall>()->Size == 2.0f);
    CHECK(Test.Values.Shapes[2].Find<FChangesTestBall>()->Weight == 5);
    CHECK(Test.GetRow("Shapes[2].Weight").Depth == 2);
    CHECK(Test.Edited == TArray<FString>{"Shapes", "Shapes", "Shapes"});
}

TEST_CASE("A list folds once it has elements")
{
    MShapesTest Test;
    CHECK_FALSE(Test.GetRow("Shapes").bFolds);
    CHECK(LPropertiesLibrary::AppendType(Test.GetRow("Shapes"), 1, Test.OnBeforeEdit));
    CHECK(Test.GetRow("Shapes").bFolds);
    CHECK(Test.GetRow("Shapes[0]").Depth > Test.GetRow("Shapes").Depth);
}

TEST_CASE("Text that no type can read is a row of its own, until a type is picked")
{
    MShapesTest Test;
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<FChangesTestValues>();
    REQUIRE(LPropertyTextLibrary::Read(Struct, &Test.Values, "Shape = { Type = \"Cone\", Size = 4.0 }\n").IsOk());
    const FPropertyPickerView Picker = LPropertiesLibrary::DescribePicker(Test.GetRow("Shape"), Test.Context);
    CHECK(Picker.Label == "Cone");
    CHECK(Picker.bMissing);
    CHECK(Picker.Chosen == IndexNone);
    const TArray<FPropertyRowView> Rows = Test.GetRows();
    const FPropertyRowView* const Kept = Rows.FindByPredicate([](const FPropertyRowView& Row)
    {
        return Row.Label == "Kept as Text";
    });
    REQUIRE(Kept != nullptr);
    CHECK(Kept->Type == EPropertyRow::ReadOnly);
    CHECK(Kept->Text == "{ Type = \"Cone\", Size = 4.0 }");
    CHECK(LPropertiesLibrary::Pick(Test.GetRow("Shape"), Test.Context, 0, {}));
    CHECK(LPropertyTextLibrary::Write(Struct, &Test.Values).IsEmpty());
}

TEST_CASE("A search and the changed values of a base reach into a value of any type")
{
    MShapesTest Test;
    Test.Values.Shape = FChangesTestBall();
    Test.Context.Search = "Weight";
    CHECK(Test.HasRow("Shape.Weight"));
    CHECK_FALSE(Test.HasRow("Shape.Size"));
    CHECK_FALSE(Test.HasRow("Title"));
    Test.Context.Search = "weight ";
    CHECK(Test.HasRow("Shape.Weight"));
    CHECK_FALSE(Test.HasRow("Shape.Size"));
    Test.Context.Search = {};

    FChangesTestValues Base;
    Base.Shape = FChangesTestBall();
    Base.Shape.Find<FChangesTestBall>()->Weight = 7;
    Test.Context.Base = &Base;
    CHECK(Test.GetRow("Shape.Weight").bChanged);
    CHECK_FALSE(Test.GetRow("Shape.Size").bChanged);
    CHECK(LPropertiesLibrary::Reset(Test.GetRow("Shape.Weight"), {}));
    CHECK(Test.Values.Shape.Find<FChangesTestBall>()->Weight == 7);

    // A base of another type has no values to compare with
    Base.Shape = FChangesTestWall();
    CHECK(Test.GetRow("Shape").bChanged);
    CHECK_FALSE(Test.GetRow("Shape.Size").bChanged);
}

TEST_CASE("Values of one type differ in their properties, and values of two types as a whole")
{
    FChangesTestValues Shown;
    FChangesTestValues Other;
    Shown.Shape = FChangesTestBall();
    Other.Shape = FChangesTestBall();
    Other.Shape.Find<FChangesTestBall>()->Weight = 4;
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<FChangesTestValues>();
    const void* const Others[] = {&Other};
    CHECK(LPropertyChangesLibrary::FindMixed(Struct, &Shown, Others) == TArray<FString>{"Shape.Weight"});
    Other.Shape = FChangesTestWall();
    CHECK(LPropertyChangesLibrary::FindMixed(Struct, &Shown, Others) == TArray<FString>{"Shape"});
    Other.Shape.Reset();
    CHECK(LPropertyChangesLibrary::FindMixed(Struct, &Shown, Others) == TArray<FString>{"Shape"});
}
