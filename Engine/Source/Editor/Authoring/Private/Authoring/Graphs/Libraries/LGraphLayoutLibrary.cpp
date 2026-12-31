#include "Authoring/Graphs/Libraries/LGraphLayoutLibrary.h"

#include "Authoring/Graphs/Types/GraphsTypes.h"
#include "Core/Reflection/Types/FReflectionInfo.h"

/** The widest box, and the step in which boxes get wider */
static constexpr float MostWidth = 360.0f;
static constexpr float WidthStep = 8.0f;

/** The space below the last row */
static constexpr float LastSpace = 8.0f;

/** The least width of a box with pins */
static constexpr float LeastWidth = 128.0f;

/** The space for the mark at the end of the title that shows the rest of a box */
static constexpr float MarkSpace = 20.0f;

/** The width of a letter of the title or a value, about */
static constexpr float LetterWidth = 7.0f;

FGraphNodeLayout LGraphLayoutLibrary::Place(const FGraphNodeDesc& Desc)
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
        Width = Pin.bLinks ? PinInset + LabelGap : Side;
        if (Pin.BeforeProperty != nullptr)
        {
            Width += GetFieldWidth(*Pin.BeforeProperty, {});
            Row.bField = true;
        }
        else if (HasLabel(Desc, Index))
        {
            Width += GuessWidth(GetLabel(Pin));
            Row.bLabel = true;
        }
        if (Pin.Property != nullptr)
        {
            Width += (HasLabel(Desc, Index) || Pin.BeforeProperty != nullptr ? FieldGap : 0.0f) + GetFieldWidth(*Pin.Property, Pin.Text);
            Row.bField = true;
        }
        RowOfPin.Add(Count);
        ++Count;
    }

    FGraphNodeLayout Layout;
    TArray<float> Middles;
    float Bottom = TitleHeight;
    const float Subject = Desc.Subject.IsEmpty() ? 0.0f : GuessWidth(Desc.Subject) + SubjectGap;
    float Width = LMathLibrary::Max(Desc.HasPins() ? LeastWidth : FGraphNodeView::PlainSize.X, GuessWidth(Desc.Title) + Subject + 32.0f + LMathLibrary::Max(Side, Desc.HasPins() ? MarkSpace : 0.0f));
    for (const FRow& Row : Rows)
    {
        const float Height = Row.bField ? FieldHeight : PinHeight;
        Middles.Add(Bottom + Height * 0.5f);
        Bottom += Height;
        Width = LMathLibrary::Max(Width, Row.Left + Row.Right + Side);
    }

    // The summary stands between the first pins when they have no names, or else below all of them
    const TArray<FString> Lines = Desc.Summary.IsEmpty() ? TArray<FString>() : Desc.Summary.Split("\n");
    const bool bBetween = !Lines.IsEmpty() && !Rows.IsEmpty() && !Rows[0].bLabel && !Rows[0].bField && (Rows.Num() == 1 || Lines.Num() == 1);
    for (const FString& Line : Lines)
    {
        Width = LMathLibrary::Max(Width, GuessWidth(Line) + (bBetween ? LMathLibrary::Max(Rows[0].Left, Side) + LMathLibrary::Max(Rows[0].Right, Side) : 2.0f * Side));
    }
    Layout.Size.X = LMathLibrary::Min(static_cast<float>(static_cast<int32>((Width + WidthStep - 1.0f) / WidthStep)) * WidthStep, MostWidth);

    if (bBetween)
    {
        Layout.Lines = FVector2(LMathLibrary::Max(Rows[0].Left, Side), Middles[0] - LineHeight * 0.5f);
        Layout.LinesEnd = Layout.Size.X - LMathLibrary::Max(Rows[0].Right, Side);
        Bottom = LMathLibrary::Max(Bottom, Layout.Lines.Y + LineHeight * static_cast<float>(Lines.Num()));
    }
    else
    {
        Layout.Lines = FVector2(Side, Bottom + 2.0f);
        Layout.LinesEnd = Layout.Size.X - Side;
        Bottom += LineHeight * static_cast<float>(Lines.Num());
    }
    if (Desc.bPicture)
    {
        Layout.Picture = FVector2((Layout.Size.X - PictureSize) * 0.5f, Bottom + LastSpace * 0.5f);
        Bottom = Layout.Picture.Y + PictureSize;
    }
    Layout.Size.Y = Bottom + (Rows.Num() + Lines.Num() > 0 ? LastSpace : 0.0f);
    for (int32 Index = 0; Index < Desc.Pins.Num(); ++Index)
    {
        // A field reaches to the right side, or to the pin there
        const FRow& Row = Rows[RowOfPin[Index]];
        Layout.Pins.Add(FVector2(Desc.Pins[Index].bInput ? PinInset : Layout.Size.X - PinInset, Middles[RowOfPin[Index]]));
        Layout.FieldEnds.Add(Layout.Size.X - (Row.Right > 0.0f ? Row.Right + FieldGap : Side));
    }
    return Layout;
}

bool LGraphLayoutLibrary::HasLabel(const FGraphNodeDesc& Desc, int32 Index)
{
    // A text or a choice without a pin says enough by itself: while it is empty, its field shows the name
    const FGraphPin& Pin = Desc.Pins[Index];
    if (!Pin.bLinks && Pin.Property != nullptr && Pin.Label.IsEmpty())
    {
        const EPropertyType Type = Pin.Property->Type;
        return Type != EPropertyType::String && Type != EPropertyType::Enum && Type != EPropertyType::AssetId;
    }

    // An own label and a value always show. Without them, one pin that runs and one other pin on each side say enough by themselves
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

float LGraphLayoutLibrary::GetFieldWidth(const FPropertyInfo& Property, FStringView Text)
{
    switch (Property.Type)
    {
    case EPropertyType::Bool:
        return 20.0f;
    case EPropertyType::Int32:
    case EPropertyType::Float:
        return 64.0f;
    case EPropertyType::Vector2:
        return 108.0f;
    case EPropertyType::Vector:
    case EPropertyType::Rotation:
        return 156.0f;
    case EPropertyType::Enum:
    {
        // As wide as its longest name
        float Width = 0.0f;
        for (const FString& Name : Property.Enum->DisplayNames)
        {
            Width = LMathLibrary::Max(Width, GuessWidth(Name));
        }
        return LMathLibrary::Clamp(Width + 30.0f, 60.0f, 150.0f);
    }
    default:
        return LMathLibrary::Clamp(GuessWidth(Text) + 34.0f, 108.0f, 220.0f);
    }
}

float LGraphLayoutLibrary::GuessWidth(FStringView Text)
{
    return LetterWidth * static_cast<float>(Text.Len());
}
