#include "GameUI/UI/SWidgetScreen.h"

#include "GameUI/Library/FWidgetLayout.h"
#include "GameUI/MWidgetScreen.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MTexture.h"
#include "UI/Widgets/SUICanvas.h"

void SWidgetScreen::DrawWidgets(const SUICanvas& Canvas, const MWidgetScreen& Screen, const FWidgetBindings& Bindings, float Scale)
{
    for (int32 Index = 0; Index < Screen.Tree.Nodes.Num(); ++Index)
    {
        if (Screen.Rects[Index].bShown)
        {
            DrawWidget(Canvas, Screen, Index, Bindings, Scale);
        }
    }
}

void SWidgetScreen::DrawWidget(const SUICanvas& Canvas, const MWidgetScreen& Screen, int32 Index, const FWidgetBindings& Bindings, float Scale)
{
    const FWidgetNode& Node = Screen.Tree.Nodes[Index];
    const FWidgetRect& Rect = Screen.Rects[Index];
    const FWidgetStyle& Style = FWidgetLayout::FindStyle(Screen.Styles, Node.Style);
    const FColor* const Bound = Node.Color.IsEmpty() ? nullptr : Bindings.Colors.Find(Node.Color);
    const bool bFocused = Index == Screen.Focused;
    const FColor Background = bFocused ? Style.FocusBackground : Style.Background;
    if (Background.A > 0)
    {
        Canvas.FillRect(Rect.Position, Rect.Position + Rect.Size, Background);
    }
    switch (Node.Kind)
    {
    case EWidgetKind::Panel:
        break;
    case EWidgetKind::Bar:
    {
        const float* const Value = Bindings.Numbers.Find(Node.Value);
        const float Fraction = FMath::Clamp(Value != nullptr ? *Value : 0.0f, 0.0f, 1.0f);
        Canvas.FillRect(Rect.Position, Rect.Position + FVector2{Rect.Size.X * Fraction, Rect.Size.Y}, Bound != nullptr ? *Bound : Style.Fill);
        break;
    }
    case EWidgetKind::Image:
        DrawImage(Canvas, Screen.Assets, Node.Image, Rect, Bound != nullptr ? *Bound : Style.Color);
        break;
    case EWidgetKind::Text:
    case EWidgetKind::Button:
    {
        const FColor Color = bFocused ? Style.FocusColor : (Bound != nullptr ? *Bound : Style.Color);
        DrawText(Canvas, Screen.GetStyleFont(Node.Style), Node.Align, Rect, FWidgetLayout::ResolveText(Node.Text, Bindings), Style.FontSize * Scale, Color);
        break;
    }
    }
}


void SWidgetScreen::DrawImage(const SUICanvas& Canvas, MRenderAssets& Assets, FAssetId Image, const FWidgetRect& Rect, FColor Color)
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
    Canvas.Image(Texture->GetUITextureId(), Rect.Position, Rect.Position + Rect.Size, Color);
}

void SWidgetScreen::DrawText(const SUICanvas& Canvas, FUIFont Font, EWidgetAlign Align, const FWidgetRect& Rect, FStringView Text, float FontSize, FColor Color)
{
    if (!Font.IsValid())
    {
        return;
    }
    const FVector2 TextSize = SUICanvas::MeasureText(Font, FontSize, Text);
    const float Room = Rect.Size.X - TextSize.X;
    const float Left = Rect.Position.X + FWidgetLayout::GetAlignOffset(Align, Room);
    const float Top = Rect.Position.Y + (Rect.Size.Y - TextSize.Y) * 0.5f;
    Canvas.Text(Font, FontSize, {FMath::Floor(Left), FMath::Floor(Top)}, Text, Color);
}
