#include "GameUI/MWidgetScreen.h"

#include "Assets/MAssetManager.h"
#include "Assets/MAssetRegistry.h"
#include "FileSystem/FileSystemTypes.h"
#include "FileSystem/Library/FPath.h"
#include "GameUI/Library/FWidgetFile.h"
#include "GameUI/Library/FWidgetLayout.h"
#include "Rendering/MTexture.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUIPainter.h"

static constexpr FLogCategory LogGameUI{"GameUI"};

TResult<TUniquePtr<MWidgetScreen>> MWidgetScreen::Load(MAssetManager& Assets, MUIContext& UI, FAssetId WidgetId)
{
    TUniquePtr<MWidgetScreen> Screen(new MWidgetScreen(Assets, UI, WidgetId));
    if (const TResult<void> Loaded = Screen->Reload(); Loaded.IsError())
    {
        return Loaded.GetError();
    }
    return Screen;
}

MWidgetScreen::MWidgetScreen(MAssetManager& InAssets, MUIContext& InUI, FAssetId InWidgetId)
    : Assets(InAssets), UI(InUI), WidgetId(InWidgetId)
{
}

TResult<void> MWidgetScreen::Reload()
{
    // The widgets, then the styles they name, then a font for each style
    const TResult<FString> Path = Assets.GetRegistry().FindSourcePath(WidgetId, EAssetType::Widget);
    const TResult<FString> Text = Assets.LoadText(WidgetId, EAssetType::Widget);
    if (Text.IsError())
    {
        return Text.GetError();
    }
    TResult<FWidgetTree> Parsed = FWidgetFile::ParseTree(Text.GetValue(), FPath::GetFileName(Path.GetValue()));
    if (Parsed.IsError())
    {
        return Parsed.GetError();
    }
    FWidgetStyleSet NewStyles;
    FString NewStyleFile;
    if (Parsed->Styles.IsValid())
    {
        const TResult<FString> StyleText = Assets.LoadText(Parsed->Styles, EAssetType::Style);
        if (StyleText.IsError())
        {
            return StyleText.GetError();
        }
        const TResult<FString> StylePath = Assets.GetRegistry().FindSourcePath(Parsed->Styles, EAssetType::Style);
        NewStyleFile = StylePath.IsOk() ? FPath::Normalize(StylePath.GetValue()) : FString();
        TResult<FWidgetStyleSet> ParsedStyles = FWidgetFile::ParseStyles(StyleText.GetValue(), FPath::GetFileName(NewStyleFile));
        if (ParsedStyles.IsError())
        {
            return ParsedStyles.GetError();
        }
        NewStyles = ParsedStyles.StealValue();
    }
    TMap<FString, FUIFont> NewFonts;
    for (const FWidgetStyle& Style : NewStyles.Styles)
    {
        if (!Style.Font.IsValid())
        {
            continue;
        }
        const TResult<FString> FontPath = Assets.GetRegistry().FindSourcePath(Style.Font, EAssetType::Font);
        const FUIFont Font = FontPath.IsOk() ? UI.FindOrAddFont(FontPath.GetValue()) : FUIFont{};
        if (!Font.IsValid())
        {
            return MakeError("The style '{}' names a font that cannot be read.", Style.Name);
        }
        NewFonts.Add(Style.Name, Font);
    }

    // The focus stays on the button of the same name
    const FString FocusedName = GetFocusedButton();
    Tree = Parsed.StealValue();
    Styles = MoveTemp(NewStyles);
    Fonts = MoveTemp(NewFonts);
    WidgetFile = FPath::Normalize(Path.GetValue());
    StyleFile = NewStyleFile;
    Focused = -1;
    Focus(FocusedName);
    return {};
}

void MWidgetScreen::Draw(SUIPainter& Painter, const FWidgetBindings& Bindings)
{
    if (HasChangedFiles())
    {
        if (const TResult<void> Reloaded = Reload(); Reloaded.IsError())
        {
            FLog::Warning(LogGameUI, "The screen keeps its last look: {}", Reloaded.GetError().Message);
        }
    }

    // Laid out in the screen's own units, then scaled to the painter's points
    const float Scale = GetScale(Painter.GetSize().Y);
    Rects = FWidgetLayout::Arrange(Tree, Painter.GetSize() / Scale, Bindings, [this](const FWidgetNode& Node, FStringView Text)
    {
        return SUIPainter::MeasureText(GetStyleFont(Node.Style), FindStyle(Node.Style).FontSize, Text);
    });
    for (FWidgetRect& Rect : Rects)
    {
        Rect.Position *= Scale;
        Rect.Size *= Scale;
    }

    // The mouse focuses the button it moves onto, and a click chooses it
    const FString Hovered = Painter.IsHovered() ? FindButton(Painter.GetMousePosition()) : FString();
    if (!Hovered.IsEmpty() && Painter.HasMouseMoved())
    {
        Focus(Hovered);
    }
    ClickedButton = Painter.WasClicked() ? Hovered : FString();
    if (Focused < 0)
    {
        MoveFocus(0);
    }

    for (int32 Index = 0; Index < Tree.Nodes.Num(); ++Index)
    {
        const FWidgetNode& Node = Tree.Nodes[Index];
        const FWidgetRect& Rect = Rects[Index];
        if (!Rect.bShown)
        {
            continue;
        }
        const FWidgetStyle& Style = FindStyle(Node.Style);
        const FColor* const Bound = Node.Color.IsEmpty() ? nullptr : Bindings.Colors.Find(Node.Color);
        const bool bFocused = Index == Focused;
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
            if (const TSharedPtr<MTexture> Texture = Node.Image.IsValid() ? Assets.FindTexture(Node.Image) : TSharedPtr<MTexture>())
            {
                Painter.Image(Texture->GetUITextureId(), Rect.Position + Rect.Size * 0.5f, Rect.Size, 0.0f, Bound != nullptr ? *Bound : Style.Color);
            }
            else if (Node.Image.IsValid())
            {
                Assets.RequestTexture(Node.Image);
            }
            break;
        case EWidgetKind::Text:
        case EWidgetKind::Button:
        {
            const FUIFont Font = GetStyleFont(Node.Style);
            if (!Font.IsValid())
            {
                break;
            }
            const FString Text = FWidgetLayout::ResolveText(Node.Text, Bindings);
            const float FontSize = Style.FontSize * Scale;
            const FVector2 TextSize = SUIPainter::MeasureText(Font, FontSize, Text);
            const float Left = Node.Align == EWidgetAlign::Left ? Rect.Position.X : (Node.Align == EWidgetAlign::Center ? Rect.Position.X + (Rect.Size.X - TextSize.X) * 0.5f : Rect.Position.X + Rect.Size.X - TextSize.X);
            const float Top = Rect.Position.Y + (Rect.Size.Y - TextSize.Y) * 0.5f;
            const FColor Color = bFocused ? Style.FocusColor : (Bound != nullptr ? *Bound : Style.Color);
            Painter.Text(Font, FontSize, {FMath::Floor(Left), FMath::Floor(Top)}, Text, Color);
            break;
        }
        }
    }
}

void MWidgetScreen::MoveFocus(int32 Step)
{
    // The shown buttons, in the tree's order
    TArray<int32> Buttons;
    for (int32 Index = 0; Index < Tree.Nodes.Num(); ++Index)
    {
        if (Tree.Nodes[Index].Kind == EWidgetKind::Button && (!Rects.IsValidIndex(Index) || Rects[Index].bShown))
        {
            Buttons.Add(Index);
        }
    }
    if (Buttons.IsEmpty())
    {
        Focused = -1;
        return;
    }
    const int32 Place = Buttons.Find(Focused);
    const int32 Next = Place == IndexNone ? 0 : ((Place + Step) % Buttons.Num() + Buttons.Num()) % Buttons.Num();
    Focused = Buttons[Next];
}

void MWidgetScreen::Focus(FStringView Name)
{
    for (int32 Index = 0; Index < Tree.Nodes.Num(); ++Index)
    {
        if (Tree.Nodes[Index].Kind == EWidgetKind::Button && Tree.Nodes[Index].Name == Name)
        {
            Focused = Index;
        }
    }
}

FString MWidgetScreen::GetFocusedButton() const
{
    return Tree.Nodes.IsValidIndex(Focused) ? Tree.Nodes[Focused].Name : FString();
}

FString MWidgetScreen::FindButton(FVector2 Point) const
{
    for (int32 Index = 0; Index < Tree.Nodes.Num() && Index < Rects.Num(); ++Index)
    {
        if (Tree.Nodes[Index].Kind == EWidgetKind::Button && Rects[Index].bShown && Rects[Index].Contains(Point))
        {
            return Tree.Nodes[Index].Name;
        }
    }
    return {};
}

const FWidgetStyle& MWidgetScreen::FindStyle(FStringView Name) const
{
    static const FWidgetStyle Plain;
    for (const FWidgetStyle& Style : Styles.Styles)
    {
        if (Style.Name == Name)
        {
            return Style;
        }
    }
    return Plain;
}

FUIFont MWidgetScreen::GetStyleFont(FStringView Name) const
{
    const FUIFont* const Font = Fonts.Find(FString(Name));
    return Font != nullptr ? *Font : FUIFont{};
}

bool MWidgetScreen::HasChangedFiles() const
{
    for (const FFileChange& Change : Assets.GetChangedFiles())
    {
        if (Change.Path == WidgetFile || (!StyleFile.IsEmpty() && Change.Path == StyleFile))
        {
            return true;
        }
    }
    return false;
}
