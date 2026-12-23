#include "GameUI/UI/SWidgetScreen.h"

#include "GameUI/Library/FWidgetLayout.h"
#include "GameUI/MWidget.h"
#include "GameUI/MWidgetScreen.h"
#include "Reflection/Library/FReflection.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MTexture.h"
#include "UI/MUIWidgetRecorder.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

void SWidgetScreen::DrawWidgets(const SUICanvas& Canvas, const MWidgetScreen& Screen, const FWidgetBindings& Bindings, float Scale)
{
    // While the inspector looks, each widget records inside its parent's record
    MUIWidgetRecorder* const Recorder = SUI::FindRecording();
    TArray<int32> Records;
    const int32 ScreenRecord = Recorder != nullptr ? RecordScreen(Canvas, Screen, *Recorder) : -1;
    if (Recorder != nullptr)
    {
        Records.SetNum(Screen.Tree.Nodes.Num(), -1);
    }
    for (int32 Index = 0; Index < Screen.Tree.Nodes.Num(); ++Index)
    {
        if (!Screen.Rects[Index].bShown)
        {
            continue;
        }
        DrawWidget(Canvas, Screen, Index, Bindings, Scale);
        if (Recorder != nullptr)
        {
            const int32 Parent = Screen.Tree.Nodes[Index].ParentIndex;
            Records[Index] = RecordWidget(Canvas, Screen, Index, Parent >= 0 ? Records[Parent] : ScreenRecord, *Recorder);
        }
    }
}

int32 SWidgetScreen::RecordScreen(const SUICanvas& Canvas, const MWidgetScreen& Screen, MUIWidgetRecorder& Recorder)
{
    const FStringView File = Screen.WidgetFile;
    const int32 Slash = File.FindLastChar('/');
    const FStringView Name = Slash == IndexNone ? File : File.RightChop(Slash + 1);
    const int32 Dot = Name.FindLastChar('.');
    FUIWidgetRecord Record;
    Record.Type = "Screen";
    Record.Id = FString(Dot == IndexNone ? Name : Name.Left(Dot));
    Record.Min = Canvas.GetOrigin();
    Record.Max = Canvas.GetOrigin() + Canvas.GetSize();
    Record.Site = FUISite::Here();
    Record.bHovered = Canvas.IsHovered();
    Record.AssetFile = Screen.WidgetFile;
    Record.AssetLine = Screen.Tree.Line;
    if (!Screen.StyleFile.IsEmpty())
    {
        const FStringView Styles = Screen.StyleFile;
        FUIWidgetRecord::FFact Fact;
        Fact.Name = "Styles";
        Fact.Value = FString(Styles.RightChop(Styles.FindLastChar('/') + 1));
        Record.Facts.Add(MoveTemp(Fact));
    }
    return Recorder.AddWidget(MoveTemp(Record), Canvas.IsBehindPanels());
}

int32 SWidgetScreen::RecordWidget(const SUICanvas& Canvas, const MWidgetScreen& Screen, int32 Index, int32 Parent, MUIWidgetRecorder& Recorder)
{
    const FWidgetNode& Node = Screen.Tree.Nodes[Index];
    const FWidgetRect& Rect = Screen.Rects[Index];
    const FVector2 Min = Canvas.GetOrigin() + Rect.Position;
    FUIWidgetRecord Record;
    Record.Type = Node.Type == EWidgetType::Custom ? FStringView(Node.Class) : GetEnumName(Node.Type);
    Record.Id = Node.Name;
    Record.Min = Min;
    Record.Max = Min + Rect.Size;
    Record.Parent = Parent;
    Record.Site = FUISite::Here();
    Record.bHovered = Canvas.IsHovered() && Rect.Contains(Canvas.GetMousePosition());
    Record.bFocused = Index == Screen.Focused;
    Record.AssetFile = Screen.WidgetFile;
    Record.AssetLine = Node.Line;

    // The fields the file sets, as it writes them
    FUIWidgetRecord::FFact AnchorFact;
    AnchorFact.Name = "Anchor";
    AnchorFact.Value = FString::Format("{} · {:g}, {:g}", GetEnumName(Node.Anchor), Node.Offset.X, Node.Offset.Y);
    Record.Facts.Add(MoveTemp(AnchorFact));
    const FStringView Names[] = {"Follow", "Style", "Text", "Value", "Color", "Visible"};
    const FString* const Values[] = {&Node.Follow, &Node.Style, &Node.Text, &Node.Value, &Node.Color, &Node.Visible};
    for (int32 Field = 0; Field < 6; ++Field)
    {
        if (!Values[Field]->IsEmpty())
        {
            FUIWidgetRecord::FFact Fact;
            Fact.Name = Names[Field];
            Fact.Value = *Values[Field];
            Record.Facts.Add(MoveTemp(Fact));
        }
    }
    return Recorder.AddWidget(MoveTemp(Record));
}

template <typename EnumType>
FStringView SWidgetScreen::GetEnumName(EnumType Value)
{
    const FEnumInfo& Enum = FReflection::GetEnum<EnumType>();
    const int32 Found = Enum.Find(static_cast<int64>(Value));
    return Found == IndexNone ? FStringView() : FStringView(Enum.Names[Found]);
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
    switch (Node.Type)
    {
    case EWidgetType::Panel:
        break;
    case EWidgetType::Custom:
        if (Node.Object.Widget != nullptr)
        {
            Node.Object.Widget->OnDraw(Canvas, Rect, Bindings, Screen.Localization, Scale);
        }
        break;
    case EWidgetType::Bar:
    {
        const float* const Value = Bindings.Numbers.Find(Node.Value);
        const float Fraction = FMath::Clamp(Value != nullptr ? *Value : 0.0f, 0.0f, 1.0f);
        Canvas.FillRect(Rect.Position, Rect.Position + FVector2(Rect.Size.X * Fraction, Rect.Size.Y), Bound != nullptr ? *Bound : Style.Fill);
        break;
    }
    case EWidgetType::Image:
        DrawImage(Canvas, Screen.Assets, Node.Image, Rect, Bound != nullptr ? *Bound : Style.Color);
        break;
    case EWidgetType::Text:
    case EWidgetType::Button:
    {
        const FColor Color = bFocused ? Style.FocusColor : (Bound != nullptr ? *Bound : Style.Color);
        DrawText(Canvas, Screen.GetStyleFont(Node.Style), Node.Align, Rect, Screen.Words.GetShown(Index), Style.FontSize * Scale, Color);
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
    Canvas.SetSharpPixels(Texture->HasSharpPixels());
    Canvas.Image(Texture->GetUITextureId(), Rect.Position, Rect.Position + Rect.Size, Color);
    Canvas.SetSharpPixels(false);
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
    Canvas.Text(Font, FontSize, FVector2(FMath::Floor(Left), FMath::Floor(Top)), Text, Color);
}
