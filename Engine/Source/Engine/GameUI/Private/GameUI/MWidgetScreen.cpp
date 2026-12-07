#include "GameUI/MWidgetScreen.h"

#include "Assets/MAssetRegistry.h"
#include "FileSystem/FileSystemTypes.h"
#include "FileSystem/Library/FPath.h"
#include "GameUI/Library/FWidgetFile.h"
#include "GameUI/Library/FWidgetLayout.h"
#include "GameUI/SWidgetScreen.h"
#include "Rendering/MRenderAssets.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUIPainter.h"

static constexpr FLogCategory LogGameUI{"GameUI"};

TResult<TUniquePtr<MWidgetScreen>> MWidgetScreen::Load(MRenderAssets& Assets, MUIContext& UI, FAssetId WidgetId)
{
    TUniquePtr<MWidgetScreen> Screen(new MWidgetScreen(Assets, UI, WidgetId));
    if (const TResult<void> Loaded = Screen->Reload(); Loaded.IsError())
    {
        return Loaded.GetError();
    }
    return Screen;
}

MWidgetScreen::MWidgetScreen(MRenderAssets& InAssets, MUIContext& InUI, FAssetId InWidgetId)
    : Assets(InAssets), UI(InUI), WidgetId(InWidgetId)
{
}

TResult<void> MWidgetScreen::Reload()
{
    // The widgets, then the styles they name, then a font for each style
    const MAssetRegistry& Registry = Assets.GetRegistry();
    const TResult<FString> Path = Registry.FindSourcePath(WidgetId, EAssetType::Widget);
    if (Path.IsError())
    {
        return Path.GetError();
    }
    const TResult<FString> Text = Registry.LoadText(WidgetId, EAssetType::Widget);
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
    if (const TResult<void> Read = ReadStyles(Parsed->Styles, NewStyles, NewStyleFile); Read.IsError())
    {
        return Read;
    }
    TResult<TMap<FString, FUIFont>> NewFonts = LoadFonts(NewStyles);
    if (NewFonts.IsError())
    {
        return NewFonts.GetError();
    }

    // The focus stays on the button of the same name
    const FString FocusedName = GetFocusedButton();
    Tree = Parsed.StealValue();
    Styles = MoveTemp(NewStyles);
    Fonts = NewFonts.StealValue();
    WidgetFile = FPath::Normalize(Path.GetValue());
    StyleFile = NewStyleFile;
    Focused = -1;
    Focus(FocusedName);
    return {};
}

TResult<void> MWidgetScreen::ReadStyles(FAssetId StylesId, FWidgetStyleSet& OutStyles, FString& OutStyleFile) const
{
    if (!StylesId.IsValid())
    {
        return {};
    }
    const MAssetRegistry& Registry = Assets.GetRegistry();
    const TResult<FString> StyleText = Registry.LoadText(StylesId, EAssetType::Style);
    if (StyleText.IsError())
    {
        return StyleText.GetError();
    }
    const TResult<FString> StylePath = Registry.FindSourcePath(StylesId, EAssetType::Style);
    OutStyleFile = StylePath.IsOk() ? FPath::Normalize(StylePath.GetValue()) : FString();
    TResult<FWidgetStyleSet> Parsed = FWidgetFile::ParseStyles(StyleText.GetValue(), FPath::GetFileName(OutStyleFile));
    if (Parsed.IsError())
    {
        return Parsed.GetError();
    }
    OutStyles = Parsed.StealValue();
    return {};
}

TResult<TMap<FString, FUIFont>> MWidgetScreen::LoadFonts(const FWidgetStyleSet& StyleSet) const
{
    TMap<FString, FUIFont> Loaded;
    for (const FWidgetStyle& Style : StyleSet.Styles)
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
        Loaded.Add(Style.Name, Font);
    }
    return Loaded;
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

    const float Scale = GetScale(Painter.GetSize().Y);
    Rects = FWidgetLayout::Arrange(Tree, Painter.GetSize(), Scale, Bindings, [this](const FWidgetNode& Node, FStringView Text)
    {
        return SUIPainter::MeasureText(GetStyleFont(Node.Style), FWidgetLayout::FindStyle(Styles, Node.Style).FontSize, Text);
    });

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

    SWidgetScreen::DrawWidgets(Painter, *this, Bindings, Scale);
}

void MWidgetScreen::MoveFocus(int32 Step)
{
    const TArray<int32> Buttons = FWidgetLayout::GetShownButtons(Tree, Rects);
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
    const int32 Index = FWidgetLayout::FindButton(Tree, Rects, Point);
    return Index >= 0 ? Tree.Nodes[Index].Name : FString();
}

FColor MWidgetScreen::GetStyleColor(FStringView Name) const
{
    return FWidgetLayout::FindStyle(Styles, Name).Color;
}

float MWidgetScreen::GetStyleFontSize(FStringView Name, float PictureHeight) const
{
    return FWidgetLayout::FindStyle(Styles, Name).FontSize * GetScale(PictureHeight);
}

FUIFont MWidgetScreen::GetStyleFont(FStringView Name) const
{
    const FUIFont* const Font = Fonts.Find(FString(Name));
    return Font != nullptr ? *Font : FUIFont{};
}

bool MWidgetScreen::HasChangedFiles() const
{
    for (const FFileChange& Change : Assets.GetRegistry().GetChangedFiles())
    {
        if (Change.Path == WidgetFile || (!StyleFile.IsEmpty() && Change.Path == StyleFile))
        {
            return true;
        }
    }
    return false;
}
