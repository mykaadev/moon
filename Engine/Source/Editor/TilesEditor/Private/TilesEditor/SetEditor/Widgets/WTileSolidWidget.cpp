#include "TilesEditor/SetEditor/Widgets/WTileSolidWidget.h"

#include "TilesEditor/SetEditor/Libraries/LTileSetEditsLibrary.h"
#include "TilesEditor/SetEditor/Types/FTileSetEditorData.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

/** The side of the button of a shape, the space inside of it, and the width of its lines, in UI pixels */
static constexpr float ButtonSide = 40.0f;
static constexpr float ButtonSpace = 9.0f;
static constexpr float LineWidth = 1.5f;

/** A shape that tiles often have */
struct FTileShapeButton final
{
    /** What the button says */
    FStringView Name;

    /** The shape */
    FTileInfo Shape;
};

/** A button named Name for what is inside of Points */
static FTileShapeButton MakeOutline(FStringView Name, const TArray<FVector2>& Points)
{
    FTileShapeButton Button;
    Button.Name = Name;
    Button.Shape.Solid = ETileSolid::Outline;
    Button.Shape.Points = Points;
    return Button;
}

/** All of them */
static TArray<FTileShapeButton> MakeButtons()
{
    TArray<FTileShapeButton> Buttons;
    Buttons.SetNum(2);
    Buttons[0].Name = "Only a picture";
    Buttons[0].Shape.Solid = ETileSolid::Nothing;
    Buttons[1].Name = "All of it is solid";
    const FVector2 BottomLeft = FVector2(0.0f, 0.0f);
    const FVector2 BottomRight = FVector2(1.0f, 0.0f);
    const FVector2 TopLeft = FVector2(0.0f, 1.0f);
    const FVector2 TopRight = FVector2(1.0f, 1.0f);
    const FVector2 Left = FVector2(0.0f, 0.5f);
    const FVector2 Right = FVector2(1.0f, 0.5f);
    Buttons.Add(MakeOutline("A slope up to the right", {BottomLeft, TopRight, BottomRight}));
    Buttons.Add(MakeOutline("A slope down to the right", {BottomLeft, TopLeft, BottomRight}));
    Buttons.Add(MakeOutline("The lower half of a gentle slope up", {BottomLeft, Right, BottomRight}));
    Buttons.Add(MakeOutline("The upper half of a gentle slope up", {BottomLeft, Left, TopRight, BottomRight}));
    Buttons.Add(MakeOutline("The upper half of a gentle slope down", {BottomLeft, TopLeft, Right, BottomRight}));
    Buttons.Add(MakeOutline("The lower half of a gentle slope down", {BottomLeft, Left, BottomRight}));
    Buttons.Add(MakeOutline("The lower half", {BottomLeft, Left, Right, BottomRight}));
    Buttons.Add(MakeOutline("The upper half", {Left, TopLeft, TopRight, Right}));
    return Buttons;
}

void WTileSolidWidget::Draw(FTileSetEditorData& Data, TArrayView<const int32> Chosen)
{
    static const TArray<FTileShapeButton> Buttons = MakeButtons();
    const FTileInfo* const First = LTileSetEditsLibrary::FindTile(Data.Set, Chosen[0]);
    LUILibrary::SectionLabel(Chosen.Num() == 1 ? FString::Format("Tile {}", Chosen[0]) : FString::Format("{} Tiles", Chosen.Num()));
    const float Side = LUILibrary::Scaled(ButtonSide);
    const float Space = LUILibrary::GetItemSpacing().X;
    const int32 InRow = LMathLibrary::Max(static_cast<int32>((LUILibrary::GetAvailableSize().X + Space) / (Side + Space)), 1);
    for (int32 Index = 0; Index < Buttons.Num(); ++Index)
    {
        if (Index % InRow != 0)
        {
            LUILibrary::SameLine();
        }
        const FTileInfo& Shape = Buttons[Index].Shape;
        const bool bOn = First != nullptr ? First->Solid == Shape.Solid && (Shape.Solid != ETileSolid::Outline || First->Points == Shape.Points) : Shape.Solid == ETileSolid::Nothing;
        if (DrawShape(Buttons[Index].Name, Shape, bOn))
        {
            LTileSetEditsLibrary::SetSolid(Data, Shape);
            return;
        }
    }
    LUILibrary::Space();
    if (First != nullptr)
    {
        bool bOneWay = First->bOneWay;
        if (LUILibrary::Switch("One Way", bOneWay))
        {
            LTileSetEditsLibrary::SetOneWay(Data, bOneWay);
        }
        LUILibrary::Tooltip("Stops only what comes from above in the picture, such as a platform that a character jumps up through");
        LUILibrary::Space();
    }
}

bool WTileSolidWidget::DrawShape(FStringView Name, const FTileInfo& Shape, bool bOn)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Side = LUILibrary::Scaled(ButtonSide);
    const float Space = LUILibrary::Scaled(ButtonSpace);
    const float Inner = Side - Space * 2.0f;
    const WUICanvasWidget Canvas(Name, FVector2(Side, Side));
    LUILibrary::Tooltip(Name);
    const FVector2 Low = FVector2(Space, Space);
    const FVector2 High = Low + FVector2(Inner, Inner);
    const FColor Color = bOn ? Colors.Accent : Canvas.IsHovered() ? Colors.Text : Colors.TextFaint;
    Canvas.StrokeRect(FVector2::Zero(), Canvas.GetSize(), bOn ? Colors.Accent : Colors.ControlLine);
    if (Shape.Solid == ETileSolid::Whole)
    {
        Canvas.FillRect(Low, High, Color);
    }
    else if (Shape.Solid == ETileSolid::Outline)
    {
        TArray<FVector2> Points;
        for (const FVector2 Point : Shape.Points)
        {
            Points.Add(FVector2(Low.X + Point.X * Inner, High.Y - Point.Y * Inner));
        }
        Canvas.FillConvex(Points, Color);
    }
    Canvas.StrokeRect(Low, High, Color, LUILibrary::Scaled(LineWidth));
    return Canvas.WasClicked();
}
