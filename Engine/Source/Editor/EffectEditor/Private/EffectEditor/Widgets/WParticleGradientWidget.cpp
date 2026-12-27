#include "EffectEditor/Widgets/WParticleGradientWidget.h"

#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Types/FUIDragFloat.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The height of the bar and of the marks below it, in UI pixels
static constexpr float BarHeight = 22.0f;
static constexpr float MarkHeight = 12.0f;

// How many pieces of one color the bar is drawn with
static constexpr int32 Pieces = 48;

bool WParticleGradientWidget::Draw(FStringView Id, FParticleGradient& Gradient, const FPropertyRowView&, const FPropertyGridContext&, float Width)
{
    // By field: the color whose fields show, for the whole run
    static TMap<FString, int32> Choices;
    int32& Chosen = Choices.FindOrAdd(FString(Id));
    const MUIIdScope Scope(Id);
    LUILibrary::BeginGroup();
    bool bChanged = DrawBar(Gradient, Chosen, Width);
    if (Gradient.Keys.IsValidIndex(Chosen))
    {
        FParticleGradientKey& Key = Gradient.Keys[Chosen];
        LUILibrary::SetNextWidth(Width);
        bChanged = LUILibrary::ColorHexField("Color", Key.Color) || bChanged;
        LUILibrary::SetNextWidth(Width - LUILibrary::GetFieldHeight() - LUILibrary::GetItemSpacing().X);
        FUIDragFloat Options;
        Options.Min = Chosen > 0 ? Gradient.Keys[Chosen - 1].Time : 0.0f;
        Options.Max = Chosen + 1 < Gradient.Keys.Num() ? Gradient.Keys[Chosen + 1].Time : 1.0f;
        Options.Speed = 0.005f;
        bChanged = LUILibrary::DragFloat("Time", Key.Time, Options) || bChanged;
        LUILibrary::Tooltip("When: 0 is when a particle appears, and 1 when it goes");
        LUILibrary::SameLine();
        if (LUILibrary::IconButton(EUIIcon::X, "Remove this color"))
        {
            Gradient.Keys.RemoveAt(Chosen);
            Chosen = LMathLibrary::Max(Chosen - 1, 0);
            bChanged = true;
        }
    }
    LUILibrary::EndGroup();
    return bChanged;
}

bool WParticleGradientWidget::DrawBar(FParticleGradient& Gradient, int32& Chosen, float Width)
{
    const float Bar = LUILibrary::Scaled(BarHeight);
    const float Mark = LUILibrary::Scaled(MarkHeight);
    const WUICanvasWidget Canvas("Bar", FVector2(Width, Bar + Mark));
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Side = Mark * 0.5f;
    const float Length = Width - Side * 2.0f;

    // The colors with how much shows on squares, as in a painting program
    const float Square = Bar * 0.5f;
    for (int32 Index = 0; static_cast<float>(Index) * Square < Length; ++Index)
    {
        const float Left = Side + static_cast<float>(Index) * Square;
        const float Right = LMathLibrary::Min(Left + Square, Side + Length);
        Canvas.FillRect(FVector2(Left, 0.0f), FVector2(Right, Square), Index % 2 == 0 ? FColor::FromHex(0x55585E) : FColor::FromHex(0x3A3D43));
        Canvas.FillRect(FVector2(Left, Square), FVector2(Right, Bar), Index % 2 == 0 ? FColor::FromHex(0x3A3D43) : FColor::FromHex(0x55585E));
    }
    for (int32 Piece = 0; Piece < Pieces; ++Piece)
    {
        const float From = static_cast<float>(Piece) / Pieces;
        const float To = static_cast<float>(Piece + 1) / Pieces;
        Canvas.FillRect(FVector2(Side + From * Length, 0.0f), FVector2(Side + To * Length, Bar), Gradient.Get((From + To) * 0.5f));
    }
    const float At = LMathLibrary::Clamp((Canvas.GetMousePosition().X - Side) / LMathLibrary::Max(Length, 1.0f), 0.0f, 1.0f);
    int32 Over = IndexNone;
    for (int32 Index = 0; Index < Gradient.Keys.Num(); ++Index)
    {
        const FParticleGradientKey& Key = Gradient.Keys[Index];
        const FVector2 Middle = FVector2(Side + Key.Time * Length, Bar + Mark * 0.5f);
        Canvas.FillCircle(Middle, Side * 0.8f, Key.Color.WithAlpha(255));
        Canvas.StrokeCircle(Middle, Side * 0.8f, Index == Chosen ? Colors.Accent : Colors.TextMuted, LUILibrary::Scaled(Index == Chosen ? 2.0f : 1.0f));
        if (Canvas.IsHovered() && LMathLibrary::Abs(Canvas.GetMousePosition().X - Middle.X) <= Side)
        {
            Over = Index;
        }
    }
    if (Canvas.IsHovered())
    {
        LUILibrary::Tooltip("Drag a mark to move its color. Double-click to add one");
    }
    if (Canvas.WasPressed() && Over != IndexNone)
    {
        Chosen = Over;
    }
    if (Canvas.WasDoubleClicked() && Over == IndexNone)
    {
        FParticleGradientKey Key;
        Key.Time = At;
        Key.Color = Gradient.Get(At);
        const int32 Place = Gradient.Keys.IndexOfByPredicate([At](const FParticleGradientKey& Each) { return Each.Time > At; });
        Chosen = Place != IndexNone ? Place : Gradient.Keys.Num();
        Gradient.Keys.Insert(Key, Chosen);
        return true;
    }

    // A mark stays between its neighbors
    if (Canvas.IsDragging(EUIMouseButton::Left) && Canvas.GetMouseDelta().X != 0.0f && Gradient.Keys.IsValidIndex(Chosen))
    {
        const float Least = Chosen > 0 ? Gradient.Keys[Chosen - 1].Time : 0.0f;
        const float Most = Chosen + 1 < Gradient.Keys.Num() ? Gradient.Keys[Chosen + 1].Time : 1.0f;
        Gradient.Keys[Chosen].Time = LMathLibrary::Clamp(At, Least, Most);
        return true;
    }
    return false;
}
