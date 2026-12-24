#include "Graphs/Library/FGraphLayout.h"

#include "Graphs/GraphsTypes.h"
#include "Reflection/Data/FReflectionInfo.h"

/** The widest box, and the step in which boxes get wider */
static constexpr float MostWidth = 320.0f;
static constexpr float WidthStep = 8.0f;

/** The space below the last row */
static constexpr float LastSpace = 8.0f;

/** The space before a text without a pin beside it, and between the two sides of a row */
static constexpr float Side = 10.0f;

FGraphNodeLayout FGraphLayout::Place(const FGraphNodeDesc& Desc)
{
    // What the rows of pins hold, and how wide both sides of them are
    struct FRow final
    {
        /** The widths of the two sides */
        float Left = 0.0f;
        float Right = 0.0f;

        /** True when it has a label, and when it has a field */
        bool bLabel = false;
        bool bField = false;
    };
    TArray<FRow> Rows;
    TArray<int32> RowOfPin;
    int32 Inputs = 0;
    int32 Outputs = 0;
    for (int32 Index = 0; Index < Desc.Pins.Num(); ++Index)
    {
        const FGraphPin& Pin = Desc.Pins[Index];
        int32& Count = Pin.bInput ? Inputs : Outputs;
        if (!Rows.IsValidIndex(Count))
        {
            (void)Rows.Emplace();
        }
        FRow& Row = Rows[Count];
        float& Width = Pin.bInput ? Row.Left : Row.Right;
        Width = PinInset + LabelGap;
        if (HasLabel(Desc, Index))
        {
            Width += GuessWidth(Pin.Label.IsEmpty() ? Pin.Name : Pin.Label);
            Row.bLabel = true;
        }
        if (Pin.Property != nullptr)
        {
            Width += FieldGap + GetFieldWidth(*Pin.Property);
            Row.bField = true;
        }
        RowOfPin.Add(Count);
        ++Count;
    }

    FGraphNodeLayout Layout;
    TArray<float> Middles;
    float Bottom = TitleHeight;
    float Width = FMath::Max(FGraphNodeView::PlainSize.X, GuessWidth(Desc.Title) + 32.0f + Side);
    for (const FRow& Row : Rows)
    {
        const float Height = Row.bField ? FieldHeight : PinHeight;
        Middles.Add(Bottom + Height * 0.5f);
        Bottom += Height;
        Width = FMath::Max(Width, Row.Left + Row.Right + Side);
    }
    Layout.Size.X = FMath::Min(static_cast<float>(static_cast<int32>((Width + WidthStep - 1.0f) / WidthStep)) * WidthStep, MostWidth);

    // The summary stands between the first pins when they have no names, or else below all of them
    const int32 Lines = Desc.Summary.IsEmpty() ? 0 : Desc.Summary.Split("\n").Num();
    const bool bBetween = Lines > 0 && !Rows.IsEmpty() && !Rows[0].bLabel && !Rows[0].bField && (Rows.Num() == 1 || Lines == 1);
    if (bBetween)
    {
        Layout.Lines = FVector2(FMath::Max(Rows[0].Left, Side), Middles[0] - LineHeight * 0.5f);
        Layout.LinesEnd = Layout.Size.X - FMath::Max(Rows[0].Right, Side);
        Bottom = FMath::Max(Bottom, Layout.Lines.Y + LineHeight * static_cast<float>(Lines));
    }
    else
    {
        Layout.Lines = FVector2(Side, Bottom + 2.0f);
        Layout.LinesEnd = Layout.Size.X - Side;
        Bottom += LineHeight * static_cast<float>(Lines);
    }
    Layout.Size.Y = Bottom + (Rows.Num() + Lines > 0 ? LastSpace : 0.0f);
    for (int32 Index = 0; Index < Desc.Pins.Num(); ++Index)
    {
        Layout.Pins.Add(FVector2(Desc.Pins[Index].bInput ? PinInset : Layout.Size.X - PinInset, Middles[RowOfPin[Index]]));
    }
    return Layout;
}

bool FGraphLayout::HasLabel(const FGraphNodeDesc& Desc, int32 Index)
{
    // An own label and a value always show. Without them, one pin that runs and one other pin on each side say enough by themselves
    const FGraphPin& Pin = Desc.Pins[Index];
    if (!Pin.Label.IsEmpty() || Pin.Property != nullptr)
    {
        return true;
    }
    for (int32 Other = 0; Other < Desc.Pins.Num(); ++Other)
    {
        const FGraphPin& Each = Desc.Pins[Other];
        if (Other != Index && Each.bInput == Pin.bInput && (Each.bRuns == Pin.bRuns || !Pin.bRuns))
        {
            return true;
        }
    }
    return false;
}

float FGraphLayout::GetFieldWidth(const FPropertyInfo& Property)
{
    // Each number of a vector has room for its unit too
    const float Unit = Property.Units.IsEmpty() ? 0.0f : 20.0f;
    switch (Property.Type)
    {
    case EPropertyType::Bool:
        return 20.0f;
    case EPropertyType::Int32:
    case EPropertyType::Float:
        return 64.0f;
    case EPropertyType::Vector2:
        return 108.0f + 2.0f * Unit;
    case EPropertyType::Vector:
    case EPropertyType::Rotation:
        return 156.0f + 3.0f * Unit;
    case EPropertyType::String:
        // The names in a list can be long, such as those of properties
        return Property.Options.IsEmpty() ? 100.0f : 200.0f;
    default:
        return 100.0f;
    }
}

float FGraphLayout::GuessWidth(FStringView Text)
{
    static constexpr float LetterWidth = 7.0f;
    return LetterWidth * static_cast<float>(Text.Len());
}
