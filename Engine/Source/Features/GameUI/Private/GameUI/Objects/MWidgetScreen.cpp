#include "GameUI/Objects/MWidgetScreen.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "GameUI/Libraries/LWidgetFileLibrary.h"
#include "GameUI/Libraries/LWidgetLayoutLibrary.h"
#include "GameUI/Libraries/LWidgetPathsLibrary.h"
#include "GameUI/Registries/MWidgetTypeRegistry.h"
#include "GameUI/Types/FGameUIAssetTypes.h"
#include "GameUI/Widgets/WWidgetScreenWidget.h"
#include "Localization/Subsystems/SLocalizationSubsystem.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Widgets/WUICanvasWidget.h"

static constexpr FLogCategory LogGameUI = FLogCategory("GameUI");

TResult<TUniquePtr<MWidgetScreen>> MWidgetScreen::Load(MApplication& Application, FAssetId WidgetId)
{
    TUniquePtr<MWidgetScreen> Screen(new MWidgetScreen(Application, WidgetId));
    ENGINE_RETURN_IF_ERROR(Screen->Reload());
    return Screen;
}

MWidgetScreen::MWidgetScreen(MApplication& InApplication, FAssetId InWidgetId)
    : Application(InApplication), Assets(InApplication.GetSubsystem<SRenderAssetsSubsystem>()), UI(InApplication.GetUI()),
      Localization(InApplication.GetSubsystem<SLocalizationSubsystem>()), WidgetId(InWidgetId), SeenChanges(Assets.GetRegistry().GetChangeCount())
{
}

TResult<void> MWidgetScreen::Reload()
{
    // The widgets, then the styles they name, then a font for each style
    const MAssetRegistry& Registry = Assets.GetRegistry();
    const TResult<FString> Path = Registry.FindFile(WidgetId, FGameUIAssetTypes::Widget);
    ENGINE_RETURN_IF_ERROR(Path);
    const TResult<FString> Whole = LFileSystemLibrary::ReadTextFile(Path.GetValue());
    ENGINE_RETURN_IF_ERROR(Whole);
    TResult<FWidgetTree> Parsed = LWidgetFileLibrary::ParseTree(LAssetFileLibrary::GetData(*Whole), LPathLibrary::GetFileName(Path.GetValue()),
        Application.GetRegistries().GetRegistry<MWidgetTypeRegistry>());
    ENGINE_RETURN_IF_ERROR(Parsed);

    // Lines count from the top of the asset file, where Open Code finds them
    const int32 Skipped = LAssetFileLibrary::GetDataLine(*Whole) - 1;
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
    for (const FWidgetBindingName& Name : LWidgetPathsLibrary::GetNames(Tree))
    {
        const TResult<TOptional<FWidgetPath>> Found = LWidgetPathsLibrary::Parse(Name, Application.GetComponentTypes());
        if (Found.IsError())
        {
            LLogLibrary::Warning(LogGameUI, "{}: {}", LPathLibrary::GetFileName(Path.GetValue()), Found.GetError().Message);
        }
        else if (Found->IsSet())
        {
            Paths.Add(Found->GetValue());
        }
    }
    WidgetFile = LPathLibrary::Normalize(Path.GetValue());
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
    OutStyleFile = StylePath.IsOk() ? LPathLibrary::Normalize(StylePath.GetValue()) : FString();
    TResult<FWidgetStyleSet> Parsed = LWidgetFileLibrary::ParseStyles(StyleText.GetValue(), LPathLibrary::GetFileName(OutStyleFile));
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
            LLogLibrary::Warning(LogGameUI, "The screen keeps its last look: {}", Reloaded.GetError().Message);
        }
    }
}

void MWidgetScreen::Arrange(FVector2 Size, const FWidgetBindings& Bindings)
{
    Words.Fill(Bindings);
    Rects = LWidgetLayoutLibrary::Arrange(Tree, Size, GetScale(Size.Y), Bindings, [this](int32 Index)
    {
        const FString& Style = Tree.Nodes[Index].Style;
        return WUICanvasWidget::MeasureText(GetStyleFont(Style), LWidgetLayoutLibrary::FindStyle(Styles, Style).FontSize, Words.GetShown(Index));
    });
}

void MWidgetScreen::DrawPreview(const WUICanvasWidget& Canvas, const FWidgetBindings& Bindings)
{
    // A person who edits a text sees that text, not its translation
    Focused = -1;
    Words.TakeSource(Tree, Localization);
    Arrange(Canvas.GetSize(), Bindings);
    WWidgetScreenWidget::DrawWidgets(Canvas, *this, Bindings, GetScale(Canvas.GetSize().Y));
}

void MWidgetScreen::Draw(const WUICanvasWidget& Canvas, const FWidgetBindings& GameBindings)
{
    // What the game gives counts before what a component has
    Refresh();
    Words.Translate(Tree, WidgetFile, Localization);
    const FWidgetBindings* Given = &GameBindings;
    if (!Paths.IsEmpty() || !GameBindings.LocalizedTexts.IsEmpty())
    {
        AllBindings = GameBindings;
        LWidgetPathsLibrary::AddValues(Paths, Application.GetWorld(), AllBindings);
        Words.AddLocalizedTexts(AllBindings, Localization);
        Given = &AllBindings;
    }
    const FWidgetBindings& Bindings = *Given;
    Arrange(Canvas.GetSize(), Bindings);

    // The mouse focuses the button it moves onto, and a click chooses it
    const int32 Under = Canvas.IsHovered() ? LWidgetLayoutLibrary::FindButton(Tree, Rects, Canvas.GetMousePosition()) : IndexNone;
    if (Under != IndexNone && Canvas.HasMouseMoved())
    {
        Focused = Under;
    }
    Click.Button = Under != IndexNone && Canvas.WasClicked() ? Tree.Nodes[Under].Name : FString();
    Click.Frame = Application.GetFrameCount();

    // A button that hid since the last drawing gives the focus to one that shows
    MoveFocus(0);

    WWidgetScreenWidget::DrawWidgets(Canvas, *this, Bindings, GetScale(Canvas.GetSize().Y));
}

const FString& MWidgetScreen::GetClickedButton() const
{
    // A click often closes the menu, and then no later Draw takes the click back
    return Click.GetButton(Application.GetFrameCount());
}

void MWidgetScreen::MoveFocus(int32 Step)
{
    Focused = LWidgetLayoutLibrary::MoveFocus(Tree, Rects, Focused, Step);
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
    return LWidgetLayoutLibrary::FindStyle(Styles, Name).Color;
}

FUIFont MWidgetScreen::GetStyleFont(FStringView Name) const
{
    const FUIFont* const Font = Fonts.Find(FString(Name));
    return Font != nullptr ? *Font : UI.GetToolFont(EUIFont::Text);
}
