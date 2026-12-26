#include "AnimationEditor/AnimationGraphEditor/Widgets/WBlendSpacePadWidget.h"

#include "Animation/Poses/Libraries/LBlendSharesLibrary.h"
#include "AnimationEditor/AnimationGraphEditor/Libraries/LBlendSpacePadLibrary.h"
#include "AnimationEditor/AnimationGraphEditor/Types/FAnimationGraphPaneData.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The height of a pad for one value and for two, in UI pixels
static constexpr float LineHeight = 76.0f;
static constexpr float PlaneHeight = 170.0f;

// The room around the points at the sides, and above and below them, in UI pixels
static constexpr float SideRoom = 26.0f;
static constexpr float HighRoom = 24.0f;

// How near to a point the mouse takes it, in UI pixels
static constexpr float GrabRadius = 9.0f;

WBlendSpacePadWidget::WBlendSpacePadWidget(FAnimationGraphPaneData& InData, IEditorContext& InEditor)
    : Data(InData), Editor(InEditor)
{
}

void WBlendSpacePadWidget::Draw()
{
    FBlendSpaceView View = LBlendSpacePadLibrary::Find(Data);
    if (View.Node == nullptr || View.Node->Points.IsEmpty())
    {
        return;
    }
    LUILibrary::Space();
    LUILibrary::SectionLabel("Blend Space");
    const WUICanvasWidget Canvas("BlendSpace", FVector2(LUILibrary::GetAvailableSize().X, LUILibrary::Scaled(View.bPlane ? PlaneHeight : LineHeight)));
    Canvas.FillRect(FVector2(), Canvas.GetSize(), LUILibrary::GetStyle().Colors.Field, LUILibrary::Scaled(3.0f));
    DrawBack(Canvas, View);
    const FVector2 Now = LBlendSpacePadLibrary::GetNow(Data, View);
    const int32 Hovered = DrawPoints(Canvas, View, Now);

    // Past the last point it still shows only that one
    const FVector2 On = LBlendSpacePadLibrary::ToPad(View, Now);
    const FVector2 Spot = GetSpot(Canvas, FVector2(LMathLibrary::Clamp(On.X, 0.0f, 1.0f), LMathLibrary::Clamp(On.Y, 0.0f, 1.0f)));
    Canvas.StrokeCircle(Spot, LUILibrary::Scaled(7.0f), LUILibrary::GetStyle().Colors.Accent, LUILibrary::Scaled(2.0f));
    Canvas.FillCircle(Spot, LUILibrary::Scaled(2.5f), LUILibrary::GetStyle().Colors.Accent);
    if (Canvas.IsHovered() && Hovered != IndexNone)
    {
        const FVector2 At = Hovered == Data.HeldPoint ? Data.HeldAt : View.Node->Points[Hovered].At;
        LUILibrary::Tooltip(FString::Format("{} at {}{}\nDrag it to another place.", View.Node->Points[Hovered].Sequence, At.X, View.bPlane ? FString::Format(", {}", At.Y) : FString()));
    }
    else if (Canvas.IsHovered())
    {
        LUILibrary::Tooltip("Drag to see what shows between the points.");
    }
    Drag(Canvas, View, Hovered);
}

FVector2 WBlendSpacePadWidget::GetSpot(const WUICanvasWidget& Canvas, FVector2 On)
{
    const FVector2 Room = FVector2(LUILibrary::Scaled(SideRoom), LUILibrary::Scaled(HighRoom));
    return FVector2(Room.X + On.X * (Canvas.GetSize().X - Room.X * 2.0f), Room.Y + On.Y * (Canvas.GetSize().Y - Room.Y * 2.0f));
}

void WBlendSpacePadWidget::DrawBack(const WUICanvasWidget& Canvas, const FBlendSpaceView& View) const
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FVector2 Start = GetSpot(Canvas, FVector2(0.0f, 0.0f));
    const FVector2 End = GetSpot(Canvas, FVector2(1.0f, 1.0f));
    if (View.bPlane)
    {
        Canvas.StrokeRect(Start, End, Colors.Line);
    }
    const FVector2 Middle = (Start + End) * 0.5f;
    Canvas.Line(FVector2(Start.X, Middle.Y), FVector2(End.X, Middle.Y), Colors.Line);
    if (View.bPlane)
    {
        Canvas.Line(FVector2(Middle.X, Start.Y), FVector2(Middle.X, End.Y), Colors.Line);
    }

    // The value along the line in the middle below, and that along the other way at the top
    const float Low = Canvas.GetSize().Y - LUILibrary::GetLineHeight(EUIFont::Text) - LUILibrary::Scaled(3.0f);
    const FString Along = View.bAhead ? FString("to the right") : View.Node->Value;
    Canvas.Text(FVector2(LMathLibrary::Max(Middle.X - LUILibrary::MeasureText(Along) * 0.5f, 0.0f), Low), Along, Colors.TextFaint);
    if (const FString Up = View.bAhead ? FString("ahead") : View.Node->SecondValue; View.bPlane && !Up.IsEmpty())
    {
        Canvas.Text(FVector2(LMathLibrary::Max(Middle.X - LUILibrary::MeasureText(Up) * 0.5f, 0.0f), LUILibrary::Scaled(3.0f)), Up, Colors.TextFaint);
    }
}

int32 WBlendSpacePadWidget::DrawPoints(const WUICanvasWidget& Canvas, const FBlendSpaceView& View, FVector2 Now) const
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    TArray<FVector2> Places;
    for (int32 Index = 0; Index < View.Node->Points.Num(); ++Index)
    {
        Places.Add(Index == Data.HeldPoint ? Data.HeldAt : View.Node->Points[Index].At);
    }
    const TArray<float> Shares = LBlendSharesLibrary::Get(Places, Now);
    int32 Hovered = IndexNone;
    for (int32 Index = 0; Index < Places.Num(); ++Index)
    {
        const FVector2 Spot = GetSpot(Canvas, LBlendSpacePadLibrary::ToPad(View, Places[Index]));
        const bool bUnder = Data.HeldPoint == Index || (Data.HeldPoint == IndexNone && Canvas.IsHovered() && (Canvas.GetMousePosition() - Spot).Length() < LUILibrary::Scaled(GrabRadius));
        Hovered = bUnder ? Index : Hovered;
        Canvas.FillCircle(Spot, LUILibrary::Scaled(bUnder ? 6.0f : 5.0f), Colors.TextFaint);
        Canvas.FillCircle(Spot, LUILibrary::Scaled(5.0f) * LMathLibrary::Sqrt(Shares[Index]), Colors.Warning);

        const FString& Name = View.Node->Points[Index].Sequence;
        const float Width = LUILibrary::MeasureText(Name);
        const float Left = LMathLibrary::Clamp(Spot.X - Width * 0.5f, LUILibrary::Scaled(3.0f), LMathLibrary::Max(Canvas.GetSize().X - Width - LUILibrary::Scaled(3.0f), LUILibrary::Scaled(3.0f)));
        Canvas.Text(FVector2(Left, Spot.Y - LUILibrary::GetLineHeight(EUIFont::Text) - LUILibrary::Scaled(7.0f)), Name, Shares[Index] > 0.0f ? Colors.Text : Colors.TextMuted);
    }
    return Hovered;
}

void WBlendSpacePadWidget::Drag(const WUICanvasWidget& Canvas, const FBlendSpaceView& View, int32 Hovered)
{
    const FVector2 Start = GetSpot(Canvas, FVector2(0.0f, 0.0f));
    const FVector2 Size = GetSpot(Canvas, FVector2(1.0f, 1.0f)) - Start;
    const FVector2 Mouse = Canvas.GetMousePosition() - Start;
    const FVector2 On = FVector2(Mouse.X / LMathLibrary::Max(Size.X, 1.0f), View.bPlane ? Mouse.Y / LMathLibrary::Max(Size.Y, 1.0f) : 0.5f);
    if (Canvas.WasPressed() && Hovered != IndexNone)
    {
        Data.HeldPoint = Hovered;
        Data.HeldAt = View.Node->Points[Hovered].At;
        return;
    }
    if (!Canvas.IsDragging(EUIMouseButton::Left))
    {
        if (Data.HeldPoint != IndexNone && View.Node->Points.IsValidIndex(Data.HeldPoint) && Data.HeldAt != View.Node->Points[Data.HeldPoint].At)
        {
            LBlendSpacePadLibrary::MovePoint(Data, Editor, View, Data.HeldPoint, Data.HeldAt);
        }
        Data.HeldPoint = IndexNone;
        return;
    }
    if (Data.HeldPoint != IndexNone)
    {
        // A little past the others too, so that a space can grow
        if (Canvas.GetMouseDelta() != FVector2())
        {
            const FVector2 To = LBlendSpacePadLibrary::FromPad(View, FVector2(LMathLibrary::Clamp(On.X, -0.1f, 1.1f), LMathLibrary::Clamp(On.Y, -0.1f, 1.1f)));
            Data.HeldAt = View.bPlane ? To : FVector2(To.X, Data.HeldAt.Y);
        }
        return;
    }
    if (LBlendSpacePadLibrary::CanSet(Data, View))
    {
        LBlendSpacePadLibrary::SetNow(Data, View, LBlendSpacePadLibrary::FromPad(View, FVector2(LMathLibrary::Clamp(On.X, 0.0f, 1.0f), LMathLibrary::Clamp(On.Y, 0.0f, 1.0f))));
    }
}
