#include "GameUI/MWidgetScreen.h"

#include "Application/MApplication.h"
#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "GameUI/FGameUIAssetTypes.h"
#include "GameUI/Library/FWidgetFile.h"
#include "GameUI/Library/FWidgetLayout.h"
#include "GameUI/Library/FWidgetPaths.h"
#include "GameUI/MWidgetTypes.h"
#include "GameUI/UI/SWidgetScreen.h"
#include "Localization/MLocalization.h"
#include "Rendering/MRenderAssets.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUICanvas.h"

static constexpr FLogCategory LogGameUI = FLogCategory("GameUI");

TResult<TUniquePtr<MWidgetScreen>> MWidgetScreen::Load(MApplication& Application, FAssetId WidgetId)
{
    TUniquePtr<MWidgetScreen> Screen(new MWidgetScreen(Application, WidgetId));
    ENGINE_RETURN_IF_ERROR(Screen->Reload());
    return Screen;
}

MWidgetScreen::MWidgetScreen(MApplication& InApplication, FAssetId InWidgetId)
    : Application(InApplication), Assets(InApplication.GetSubsystem<MRenderAssets>()), UI(InApplication.GetUI()),
      Localization(InApplication.GetSubsystem<MLocalization>()), WidgetId(InWidgetId), SeenChanges(Assets.GetRegistry().GetChangeCount())
{
}

TResult<void> MWidgetScreen::Reload()
{
    // The widgets, then the styles they name, then a font for each style
    const MAssetRegistry& Registry = Assets.GetRegistry();
    const TResult<FString> Path = Registry.FindFile(WidgetId, FGameUIAssetTypes::Widget);
    ENGINE_RETURN_IF_ERROR(Path);
    const TResult<FString> Whole = FFileSystem::ReadTextFile(Path.GetValue());
    ENGINE_RETURN_IF_ERROR(Whole);
    TResult<FWidgetTree> Parsed = FWidgetFile::ParseTree(FAssetFile::GetData(*Whole), FPath::GetFileName(Path.GetValue()),
        Application.GetRegistries().GetRegistry<MWidgetTypes>());
    ENGINE_RETURN_IF_ERROR(Parsed);

    // Lines count from the top of the asset file, where Open Code finds them
    const int32 Skipped = FAssetFile::GetDataLine(*Whole) - 1;
    Parsed->Line += Parsed->Line > 0 ? Skipped : 0;
    for (FWidgetNode& Node : Parsed->Nodes)
    {
        Node.Line += Node.Line > 0 ? Skipped : 0;
    }
    FWidgetStyleSet NewStyles;
    FString NewStyleFile;
    ENGINE_RETURN_IF_ERROR(ReadStyles(Parsed->Styles, NewStyles, NewStyleFile));
    TResult<TMap<FString, FUIFont>> NewFonts = LoadFonts(NewStyles);
    ENGINE_RETURN_IF_ERROR(NewFonts);

    // The focus stays on the button of the same name
    const FString FocusedName = GetFocusedButton();
    Tree = Parsed.StealValue();
    Styles = MoveTemp(NewStyles);
    Fonts = NewFonts.StealValue();
    Paths.Clear();
    for (const FWidgetBindingName& Name : FWidgetPaths::GetNames(Tree))
    {
        const TResult<TOptional<FWidgetPath>> Found = FWidgetPaths::Parse(Name, Application.GetComponentTypes());
        if (Found.IsError())
        {
            FLog::Warning(LogGameUI, "{}: {}", FPath::GetFileName(Path.GetValue()), Found.GetError().Message);
        }
        else if (Found->IsSet())
        {
            Paths.Add(Found->GetValue());
        }
    }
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
    const TResult<FString> StyleText = Registry.LoadText(StylesId, FGameUIAssetTypes::Style);
    ENGINE_RETURN_IF_ERROR(StyleText);
    const TResult<FString> StylePath = Registry.FindFile(StylesId, FGameUIAssetTypes::Style);
    OutStyleFile = StylePath.IsOk() ? FPath::Normalize(StylePath.GetValue()) : FString();
    TResult<FWidgetStyleSet> Parsed = FWidgetFile::ParseStyles(StyleText.GetValue(), FPath::GetFileName(OutStyleFile));
    ENGINE_RETURN_IF_ERROR(Parsed);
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
        const MAssetRegistry& Registry = Assets.GetRegistry();
        const FAssetId FontId = Style.Font;
        const FUIFont Font = UI.FindOrAddFont(FontId.ToString(), [&Registry, FontId]()
        {
            return Registry.LoadData(FontId, FGameUIAssetTypes::Font);
        });
        if (!Font.IsValid())
        {
            return MakeError("The style '{}' names a font that cannot be read.", Style.Name);
        }
        Loaded.Add(Style.Name, Font);
    }
    return Loaded;
}

void MWidgetScreen::Refresh()
{
    // A screen that was not drawn for a while also hears what changed meanwhile
    const TArray<FAssetId> Changed = Assets.GetRegistry().GetChangedAssets(SeenChanges);
    SeenChanges = Assets.GetRegistry().GetChangeCount();
    if (Changed.Contains(WidgetId) || Changed.Contains(Tree.Styles))
    {
        if (const TResult<void> Reloaded = Reload(); Reloaded.IsError())
        {
            FLog::Warning(LogGameUI, "The screen keeps its last look: {}", Reloaded.GetError().Message);
        }
    }
}

void MWidgetScreen::Arrange(FVector2 Size, const FWidgetBindings& Bindings)
{
    Words.Fill(Bindings);
    Rects = FWidgetLayout::Arrange(Tree, Size, GetScale(Size.Y), Bindings, [this](int32 Index)
    {
        const FString& Style = Tree.Nodes[Index].Style;
        return SUICanvas::MeasureText(GetStyleFont(Style), FWidgetLayout::FindStyle(Styles, Style).FontSize, Words.GetShown(Index));
    });
}

void MWidgetScreen::DrawPreview(const SUICanvas& Canvas, const FWidgetBindings& Bindings)
{
    // A person who edits a text sees that text, not its translation
    Focused = -1;
    Words.TakeSource(Tree, Localization);
    Arrange(Canvas.GetSize(), Bindings);
    SWidgetScreen::DrawWidgets(Canvas, *this, Bindings, GetScale(Canvas.GetSize().Y));
}

void MWidgetScreen::Draw(const SUICanvas& Canvas, const FWidgetBindings& GameBindings)
{
    // What the game gives counts before what a component has
    Refresh();
    Words.Translate(Tree, WidgetFile, Localization);
    const FWidgetBindings* Given = &GameBindings;
    if (!Paths.IsEmpty() || !GameBindings.LocalizedTexts.IsEmpty())
    {
        AllBindings = GameBindings;
        FWidgetPaths::AddValues(Paths, Application.GetWorld(), AllBindings);
        Words.AddLocalizedTexts(AllBindings, Localization);
        Given = &AllBindings;
    }
    const FWidgetBindings& Bindings = *Given;
    Arrange(Canvas.GetSize(), Bindings);

    // The mouse focuses the button it moves onto, and a click chooses it
    const int32 Under = Canvas.IsHovered() ? FWidgetLayout::FindButton(Tree, Rects, Canvas.GetMousePosition()) : IndexNone;
    if (Under != IndexNone && Canvas.HasMouseMoved())
    {
        Focused = Under;
    }
    Click.Button = Under != IndexNone && Canvas.WasClicked() ? Tree.Nodes[Under].Name : FString();
    Click.Frame = Application.GetFrameCount();

    // A button that hid since the last drawing gives the focus to one that shows
    MoveFocus(0);

    SWidgetScreen::DrawWidgets(Canvas, *this, Bindings, GetScale(Canvas.GetSize().Y));
}

const FString& MWidgetScreen::GetClickedButton() const
{
    // A click often closes the menu, and then no later Draw takes the click back
    return Click.GetButton(Application.GetFrameCount());
}

void MWidgetScreen::MoveFocus(int32 Step)
{
    Focused = FWidgetLayout::MoveFocus(Tree, Rects, Focused, Step);
}

void MWidgetScreen::Focus(FStringView Name)
{
    for (int32 Index = 0; Index < Tree.Nodes.Num(); ++Index)
    {
        if (Tree.Nodes[Index].Type == EWidgetType::Button && Tree.Nodes[Index].Name == Name)
        {
            Focused = Index;
        }
    }
}

FString MWidgetScreen::GetFocusedButton() const
{
    return Tree.Nodes.IsValidIndex(Focused) ? Tree.Nodes[Focused].Name : FString();
}

FColor MWidgetScreen::GetStyleColor(FStringView Name) const
{
    return FWidgetLayout::FindStyle(Styles, Name).Color;
}

FUIFont MWidgetScreen::GetStyleFont(FStringView Name) const
{
    const FUIFont* const Font = Fonts.Find(FString(Name));
    return Font != nullptr ? *Font : UI.GetToolFont(EUIFont::Text);
}
