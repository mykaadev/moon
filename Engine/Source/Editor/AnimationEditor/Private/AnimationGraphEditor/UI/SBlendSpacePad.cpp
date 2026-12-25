#include "AnimationGraphEditor/UI/SBlendSpacePad.h"

#include "AnimationGraphEditor/Data/FAnimationGraphPaneData.h"
#include "AnimationGraphEditor/Library/FBlendSpacePad.h"
#include "Poses/Library/FBlendShares.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

// The height of a pad for one value and for two, in UI pixels
static constexpr float LineHeight = 76.0f;
static constexpr float PlaneHeight = 170.0f;

// The room around the points at the sides, and above and below them, in UI pixels
static constexpr float SideRoom = 26.0f;
static constexpr float HighRoom = 24.0f;

// How near to a point the mouse takes it, in UI pixels
static constexpr float GrabRadius = 9.0f;

SBlendSpacePad::SBlendSpacePad(FAnimationGraphPaneData& InData, MEditorContext& InEditor)
    : Data(InData), Editor(InEditor)
{
}

void SBlendSpacePad::Draw()
{
    FBlendSpaceView View = FBlendSpacePad::Find(Data);
    if (View.Node == nullptr || View.Node->Points.IsEmpty())
    {
        return;
    }
    SUI::Space();
    SUI::SectionLabel("Blend Space");
    const SUICanvas Canvas("BlendSpace", FVector2(SUI::GetAvailableSize().X, SUI::Scaled(View.bPlane ? PlaneHeight : LineHeight)));
    Canvas.FillRect(FVector2(), Canvas.GetSize(), SUI::GetStyle().Colors.Field, SUI::Scaled(3.0f));
    DrawBack(Canvas, View);
    const FVector2 Now = FBlendSpacePad::GetNow(Data, View);
    const int32 Hovered = DrawPoints(Canvas, View, Now);

    // Past the last point it still shows only that one
    const FVector2 On = FBlendSpacePad::ToPad(View, Now);
    const FVector2 Spot = GetSpot(Canvas, FVector2(FMath::Clamp(On.X, 0.0f, 1.0f), FMath::Clamp(On.Y, 0.0f, 1.0f)));
    Canvas.StrokeCircle(Spot, SUI::Scaled(7.0f), SUI::GetStyle().Colors.Accent, SUI::Scaled(2.0f));
    Canvas.FillCircle(Spot, SUI::Scaled(2.5f), SUI::GetStyle().Colors.Accent);
    if (Canvas.IsHovered() && Hovered != IndexNone)
    {
        const FVector2 At = Hovered == Data.HeldPoint ? Data.HeldAt : View.Node->Points[Hovered].At;
        SUI::Tooltip(FString::Format("{} at {}{}\nDrag it to another place.", View.Node->Points[Hovered].Sequence, At.X, View.bPlane ? FString::Format(", {}", At.Y) : FString()));
    }
    else if (Canvas.IsHovered())
    {
        SUI::Tooltip("Drag to see what shows between the points.");
    }
    Drag(Canvas, View, Hovered);
}

FVector2 SBlendSpacePad::GetSpot(const SUICanvas& Canvas, FVector2 On)
{
    const FVector2 Room = FVector2(SUI::Scaled(SideRoom), SUI::Scaled(HighRoom));
    return FVector2(Room.X + On.X * (Canvas.GetSize().X - Room.X * 2.0f), Room.Y + On.Y * (Canvas.GetSize().Y - Room.Y * 2.0f));
}

void SBlendSpacePad::DrawBack(const SUICanvas& Canvas, const FBlendSpaceView& View) const
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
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
    const float Low = Canvas.GetSize().Y - SUI::GetLineHeight(EUIFont::Text) - SUI::Scaled(3.0f);
    const FString Along = View.bAhead ? FString("to the right") : View.Node->Value;
    Canvas.Text(FVector2(FMath::Max(Middle.X - SUI::MeasureText(Along) * 0.5f, 0.0f), Low), Along, Colors.TextFaint);
    if (const FString Up = View.bAhead ? FString("ahead") : View.Node->SecondValue; View.bPlane && !Up.IsEmpty())
    {
        Canvas.Text(FVector2(FMath::Max(Middle.X - SUI::MeasureText(Up) * 0.5f, 0.0f), SUI::Scaled(3.0f)), Up, Colors.TextFaint);
    }
}

int32 SBlendSpacePad::DrawPoints(const SUICanvas& Canvas, const FBlendSpaceView& View, FVector2 Now) const
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    TArray<FVector2> Places;
    for (int32 Index = 0; Index < View.Node->Points.Num(); ++Index)
    {
        Places.Add(Index == Data.HeldPoint ? Data.HeldAt : View.Node->Points[Index].At);
    }
    const TArray<float> Shares = FBlendShares::Get(Places, Now);
    int32 Hovered = IndexNone;
    for (int32 Index = 0; Index < Places.Num(); ++Index)
    {
        const FVector2 Spot = GetSpot(Canvas, FBlendSpacePad::ToPad(View, Places[Index]));
        const bool bUnder = Data.HeldPoint == Index || (Data.HeldPoint == IndexNone && Canvas.IsHovered() && (Canvas.GetMousePosition() - Spot).Length() < SUI::Scaled(GrabRadius));
        Hovered = bUnder ? Index : Hovered;
        Canvas.FillCircle(Spot, SUI::Scaled(bUnder ? 6.0f : 5.0f), Colors.TextFaint);
        Canvas.FillCircle(Spot, SUI::Scaled(5.0f) * FMath::Sqrt(Shares[Index]), Colors.Warning);

        const FString& Name = View.Node->Points[Index].Sequence;
        const float Width = SUI::MeasureText(Name);
        const float Left = FMath::Clamp(Spot.X - Width * 0.5f, SUI::Scaled(3.0f), FMath::Max(Canvas.GetSize().X - Width - SUI::Scaled(3.0f), SUI::Scaled(3.0f)));
        Canvas.Text(FVector2(Left, Spot.Y - SUI::GetLineHeight(EUIFont::Text) - SUI::Scaled(7.0f)), Name, Shares[Index] > 0.0f ? Colors.Text : Colors.TextMuted);
    }
    return Hovered;
}

void SBlendSpacePad::Drag(const SUICanvas& Canvas, const FBlendSpaceView& View, int32 Hovered)
{
    const FVector2 Start = GetSpot(Canvas, FVector2(0.0f, 0.0f));
    const FVector2 Size = GetSpot(Canvas, FVector2(1.0f, 1.0f)) - Start;
    const FVector2 Mouse = Canvas.GetMousePosition() - Start;
    const FVector2 On = FVector2(Mouse.X / FMath::Max(Size.X, 1.0f), View.bPlane ? Mouse.Y / FMath::Max(Size.Y, 1.0f) : 0.5f);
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
            FBlendSpacePad::MovePoint(Data, Editor, View, Data.HeldPoint, Data.HeldAt);
        }
        Data.HeldPoint = IndexNone;
        return;
    }
    if (Data.HeldPoint != IndexNone)
    {
        // A little past the others too, so that a space can grow
        if (Canvas.GetMouseDelta() != FVector2())
        {
            const FVector2 To = FBlendSpacePad::FromPad(View, FVector2(FMath::Clamp(On.X, -0.1f, 1.1f), FMath::Clamp(On.Y, -0.1f, 1.1f)));
            Data.HeldAt = View.bPlane ? To : FVector2(To.X, Data.HeldAt.Y);
        }
        return;
    }
    if (FBlendSpacePad::CanSet(Data, View))
    {
        FBlendSpacePad::SetNow(Data, View, FBlendSpacePad::FromPad(View, FVector2(FMath::Clamp(On.X, 0.0f, 1.0f), FMath::Clamp(On.Y, 0.0f, 1.0f))));
    }
}
