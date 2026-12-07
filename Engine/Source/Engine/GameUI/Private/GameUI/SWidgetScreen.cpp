#include "GameUI/SWidgetScreen.h"

#include "GameUI/Library/FWidgetLayout.h"
#include "GameUI/MWidgetScreen.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MTexture.h"
#include "UI/Widgets/SUIPainter.h"

void SWidgetScreen::DrawWidgets(SUIPainter& Painter, const MWidgetScreen& Screen, const FWidgetBindings& Bindings, float Scale)
{
    for (int32 Index = 0; Index < Screen.Tree.Nodes.Num(); ++Index)
    {
        if (Screen.Rects[Index].bShown)
        {
            DrawWidget(Painter, Screen, Index, Bindings, Scale);
        }
    }
}

void SWidgetScreen::DrawWidget(SUIPainter& Painter, const MWidgetScreen& Screen, int32 Index, const FWidgetBindings& Bindings, float Scale)
{
    const FWidgetNode& Node = Screen.Tree.Nodes[Index];
    const FWidgetRect& Rect = Screen.Rects[Index];
    const FWidgetStyle& Style = FWidgetLayout::FindStyle(Screen.Styles, Node.Style);
    const FColor* const Bound = Node.Color.IsEmpty() ? nullptr : Bindings.Colors.Find(Node.Color);
    const bool bFocused = Index == Screen.Focused;
    const FColor Background = bFocused ? Style.FocusBackground : Style.Background;
    if (Background.A > 0)
    {
        Painter.FillRect(Rect.Position, Rect.Size, Background);
    }
    switch (Node.Kind)
    {
    case EWidgetKind::Panel:
        break;
    case EWidgetKind::Bar:
    {
        const float* const Value = Bindings.Numbers.Find(Node.Value);
        const float Fraction = FMath::Clamp(Value != nullptr ? *Value : 0.0f, 0.0f, 1.0f);
        Painter.FillRect(Rect.Position, {Rect.Size.X * Fraction, Rect.Size.Y}, Bound != nullptr ? *Bound : Style.Fill);
        break;
    }
    case EWidgetKind::Image:
        DrawImage(Painter, Screen.Assets, Node.Image, Rect, Bound != nullptr ? *Bound : Style.Color);
        break;
    case EWidgetKind::Text:
    case EWidgetKind::Button:
    {
        const FColor Color = bFocused ? Style.FocusColor : (Bound != nullptr ? *Bound : Style.Color);
        DrawText(Painter, Screen.GetStyleFont(Node.Style), Node.Align, Rect, FWidgetLayout::ResolveText(Node.Text, Bindings), Style.FontSize * Scale, Color);
        break;
    }
    }
}


void SWidgetScreen::DrawImage(SUIPainter& Painter, MRenderAssets& Assets, FAssetId Image, const FWidgetRect& Rect, FColor Color)
{
    if (!Image.IsValid())
    {
        return;
    }
    const TSharedPtr<MTexture> Texture = Assets.FindTexture(Image);
    if (Texture == nullptr)
    {
        Assets.RequestTexture(Image);
        return;
    }
    Painter.Image(Texture->GetUITextureId(), Rect.Position + Rect.Size * 0.5f, Rect.Size, 0.0f, Color);
}

void SWidgetScreen::DrawText(SUIPainter& Painter, FUIFont Font, EWidgetAlign Align, const FWidgetRect& Rect, FStringView Text, float FontSize, FColor Color)
{
    if (!Font.IsValid())
    {
        return;
    }
    const FVector2 TextSize = SUIPainter::MeasureText(Font, FontSize, Text);
    const float Room = Rect.Size.X - TextSize.X;
    const float Left = Rect.Position.X + FWidgetLayout::GetAlignOffset(Align, Room);
    const float Top = Rect.Position.Y + (Rect.Size.Y - TextSize.Y) * 0.5f;
    Painter.Text(Font, FontSize, {FMath::Floor(Left), FMath::Floor(Top)}, Text, Color);
}
