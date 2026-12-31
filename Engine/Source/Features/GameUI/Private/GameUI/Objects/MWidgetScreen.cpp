#include "GameUI/Objects/MWidgetScreen.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "GameUI/Libraries/LWidgetFileLibrary.h"
#include "GameUI/Libraries/LWidgetLayoutLibrary.h"
#include "GameUI/Libraries/LWidgetPathsLibrary.h"
#include "GameUI/Types/FGameUIAssetTypes.h"
#include "GameUI/Widgets/WWidgetScreenWidget.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Localization/Subsystems/SLocalizationSubsystem.h"
#include "Platform/Objects/MWindow.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Widgets/WUICanvasWidget.h"

static constexpr FLogCategory LogGameUI = FLogCategory("GameUI");

// The platform's number of the left mouse button
static constexpr uint64 MouseLeft = 1;

TResult<TUniquePtr<MWidgetScreen>> MWidgetScreen::Load(MApplication& Application, FAssetId WidgetId)
{
    TUniquePtr<MWidgetScreen> Screen(new MWidgetScreen(Application, WidgetId));
    ENGINE_RETURN_IF_ERROR(Screen->Reload());
    return Screen;
}

MWidgetScreen::MWidgetScreen(MApplication& InApplication, FAssetId InWidgetId)
    : Application(InApplication), Assets(InApplication.GetSubsystem<SRenderAssetsSubsystem>()), UI(InApplication.GetUI()),
      Localization(InApplication.GetSubsystem<SLocalizationSubsystem>()), Input(InApplication.GetSubsystem<SInputSubsystem>()), WidgetId(InWidgetId), SeenChanges(Assets.GetRegistry().GetChangeCount())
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
    TResult<FWidgetTree> Parsed = LWidgetFileLibrary::ParseTree(LAssetFileLibrary::GetData(*Whole), LPathLibrary::GetFileName(Path.GetValue()));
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
    Layout.Reset();
    Tree = Parsed.StealValue();
    for (const FWidgetNode& Node : Tree.Nodes)
    {
        if (!Node.What.GetProblem().IsEmpty())
        {
            LLogLibrary::Warning(LogGameUI, "{}: what the widget '{}' shows {}.", LPathLibrary::GetFileName(Path.GetValue()), Node.Name, Node.What.GetProblem());
        }
    }
    Styles = MoveTemp(NewStyles);
    Fonts = NewFonts.StealValue();
    Paths.Clear();
    for (const FWidgetBindingName& Name : LWidgetPathsLibrary::GetNames(Tree))
    {
        const TResult<TOptional<FWidgetPath>> Known = LWidgetPathsLibrary::Parse(Name, Application.GetComponentTypes());
        if (Known.IsError())
        {
            LLogLibrary::Warning(LogGameUI, "{}: {}", LPathLibrary::GetFileName(Path.GetValue()), Known.GetError().Message);
        }
        else if (Known->IsSet())
        {
            Paths.Add(Known->GetValue());
        }
    }
    WidgetFile = LPathLibrary::Normalize(Path.GetValue());
    StyleFile = NewStyleFile;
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

float MWidgetScreen::GetScale(FVector2 Picture) const
{
    const float ByHeight = Picture.Y / Tree.Height;
    return Tree.Width > 0.0f ? LMathLibrary::Min(ByHeight, Picture.X / Tree.Width) : ByHeight;
}

void MWidgetScreen::Arrange(FVector2 Size, const FWidgetRect& Safe, const FWidgetBindings& Bindings)
{
    const auto MeasureText = [this](const FWidgetNode& Node, FStringView Text)
    {
        return WUICanvasWidget::MeasureText(GetStyleFont(Node.Style), LWidgetLayoutLibrary::FindStyle(Styles, Node.Style).FontSize, Text);
    };
    Layout.Arrange(FWidgetLayoutInput(Tree, Words, Bindings, Found, Localization, Size, GetScale(Size), MeasureText, Safe));
}

void MWidgetScreen::DrawPreview(const WUICanvasWidget& Canvas, const FWidgetBindings& Bindings)
{
    // A person who edits a text sees that text, not its translation
    Layout.ClearFocus();
    Found.Clear();
    Words.TakeSource(Tree, Localization);
    Arrange(Canvas.GetSize(), FWidgetRect(), Bindings);
    WWidgetScreenWidget::DrawWidgets(Canvas, *this, GetScale(Canvas.GetSize()));
}

void MWidgetScreen::Draw(const WUICanvasWidget& Canvas, const FWidgetBindings& Bindings)
{
    Refresh();
    Words.Translate(Tree, WidgetFile, Localization);
    Found.Clear();
    LWidgetPathsLibrary::AddValues(Paths, Application.GetWorld(), Found);
    AddDeviceFlags();
    Layout.Scroll(Canvas.GetMousePosition(), Canvas.GetWheel());

    // The part of the window that no notch covers, as far as the canvas is there
    Drawn.Position = Canvas.GetOrigin();
    Drawn.Size = Canvas.GetSize();
    FWidgetRect Safe;
    Application.GetSubsystem<MWindow>().GetSafeArea(Safe.Position, Safe.Size);
    Safe = LWidgetLayoutLibrary::GetShared(Safe, Drawn);
    Safe.Position -= Drawn.Position;
    DrawnScale = GetScale(Canvas.GetSize());
    Arrange(Canvas.GetSize(), Safe, Bindings);
    Input.GetPointers().Offer(*this);

    // The mouse focuses the button it moves onto
    const int32 Under = Canvas.IsHovered() ? Layout.FindButtonAt(Canvas.GetMousePosition()) : IndexNone;
    if (Under != IndexNone && Canvas.HasMouseMoved())
    {
        Layout.Focus(Under);
    }

    // A button that hid since the last drawing gives the focus to one that shows
    Layout.MoveFocus(0);
    WWidgetScreenWidget::DrawWidgets(Canvas, *this, DrawnScale);
}

void MWidgetScreen::AddDeviceFlags()
{
    const EInputDevice Device = Input.GetPlayerDevice();
    Found.Flags.Add("Input.Keys", Device == EInputDevice::Keyboard);
    Found.Flags.Add("Input.Gamepad", Device == EInputDevice::Gamepad);
    Found.Flags.Add("Input.Touch", Device == EInputDevice::Touch);
}

bool MWidgetScreen::ClaimPointer(const FPointer& Pointer)
{
    // The right and the other buttons of the mouse choose nothing
    const bool bFinger = Pointer.Kind == EPointerKind::Finger;
    if (!Drawn.Contains(Pointer.Position) || (!bFinger && Pointer.Device != MouseLeft))
    {
        return false;
    }
    const FVector2 Point = Pointer.Position - Drawn.Position;
    const int32 Under = Layout.FindHoldableAt(Point, bFinger);
    if (Under == IndexNone)
    {
        return false;
    }
    const FWidgetPlace& Place = Layout.GetPlaces()[Under];
    Held.Emplace(Pointer.Id, Place.Id, FWidgetHold(Place.Rect, Point, Point, DrawnScale));
    if (Tree.Nodes[Place.Node].IsButton())
    {
        Layout.Focus(Under);
    }
    return true;
}

void MWidgetScreen::HoldPointer(const FPointer& Pointer)
{
    FHeld* const Press = Held.FindByPredicate([&Pointer](const FHeld& Known) { return Known.Pointer == Pointer.Id; });
    const int32 At = Press != nullptr ? Layout.FindById(Press->Widget) : IndexNone;
    if (At == IndexNone)
    {
        return;
    }
    const FVector2 Before = Press->Hold.Position;
    Press->Hold.Position = Pointer.Position - Drawn.Position;
    Press->Hold.Rect = Layout.GetPlaces()[At].Rect;
    Press->Hold.Scale = DrawnScale;

    // A finger that moves on a list, or on a button in one, scrolls it. What takes presses in its own way, such as a stick, keeps them
    const TAnyOf<FWidgetContent>& What = Tree.Nodes[Layout.GetPlaces()[At].Node].What;
    const bool bKeeps = What.IsSet() && What.Get()->TakesPresses() && !What.Get()->IsButton();
    if (Pointer.Kind == EPointerKind::Finger && Pointer.bMoved && !bKeeps)
    {
        const float From = Press->bScrolls ? Before.Y : Press->Hold.Start.Y;
        Press->bScrolls = Layout.ScrollAround(At, (From - Press->Hold.Position.Y) / DrawnScale) || Press->bScrolls;
    }
    if (!Press->bScrolls && What.IsSet())
    {
        What.Get()->OnHeld(Press->Hold, Input);
    }
}

void MWidgetScreen::ReleasePointer(const FPointer& Pointer)
{
    const int32 Index = Held.IndexOfByPredicate([&Pointer](const FHeld& Known) { return Known.Pointer == Pointer.Id; });
    if (Index == IndexNone)
    {
        return;
    }

    // A click is a press that goes up where it went down
    const FHeld Press = Held[Index];
    Held.RemoveAt(Index);
    const int32 Under = Layout.FindButtonAt(Pointer.Position - Drawn.Position);
    if (!Pointer.bCanceled && !Press.bScrolls && Under != IndexNone && Layout.GetPlaces()[Under].Id == Press.Widget)
    {
        Clicked = Layout.GetButton(Under);
        ClickedFrame = Application.GetFrameCount();
    }
}

bool MWidgetScreen::ClaimWheel(FVector2 Position)
{
    return Drawn.Contains(Position) && Layout.CanScrollAt(Position - Drawn.Position);
}

const FWidgetHold* MWidgetScreen::FindHold(const FWidgetPlace& Place) const
{
    const FHeld* const Press = Held.FindByPredicate([&Place](const FHeld& Known) { return Known.Widget == Place.Id && !Known.bScrolls; });
    const bool bAway = Press != nullptr && Tree.Nodes[Place.Node].IsButton() && !Place.Rect.Contains(Press->Hold.Position);
    return bAway || Press == nullptr ? nullptr : &Press->Hold;
}

const FWidgetButton& MWidgetScreen::GetClicked() const
{
    static const FWidgetButton None;
    return Application.GetFrameCount() == ClickedFrame ? Clicked : None;
}

FColor MWidgetScreen::GetStyleColor(FStringView Name) const
{
    return LWidgetLayoutLibrary::FindStyle(Styles, Name).Color;
}

FUIFont MWidgetScreen::GetStyleFont(FStringView Name) const
{
    const FUIFont* const Font = Fonts.Find(Name);
    return Font != nullptr ? *Font : UI.GetToolFont(EUIFont::Text);
}
