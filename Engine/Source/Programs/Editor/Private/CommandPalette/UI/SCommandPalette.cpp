#include "CommandPalette/UI/SCommandPalette.h"

#include "Application/MApplication.h"
#include "CommandPalette/Library/FPalette.h"
#include "Commands/MCommands.h"
#include "MEditor.h"
#include "Menus/UI/SMenuList.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

// The id of the palette's dialog
static constexpr FStringView PaletteId = "CommandPalette";

SCommandPalette::SCommandPalette(MEditor& InEditor)
    : MEditorTool(InEditor.GetApplication().GetUI().GetPanels()), Editor(InEditor)
{
}

void SCommandPalette::Open()
{
    FPalette::RequestOpen(Data);
}

void SCommandPalette::DrawOverlay()
{
    if (FPalette::TakeOpenRequest(Data))
    {
        SUI::OpenConfirm(PaletteId);
    }
    if (!SUI::BeginDialog(PaletteId))
    {
        return;
    }

    // The arrows choose and Enter runs
    const TArray<const FCommandDesc*> Matches = FPalette::FindMatches(Data, Editor);
    const bool bDown = SUI::IsShortcutPressed("Down", true);
    const bool bUp = SUI::IsShortcutPressed("Up", true);
    const int32 ChosenIndex = FPalette::Choose(Data, Matches, (bDown ? 1 : 0) - (bUp ? 1 : 0));
    const float Width = SUI::Scaled(780.0f);
    const float Height = SUI::Scaled(380.0f);
    const float ListWidth = SUI::Scaled(340.0f);
    DrawSearch(Width);
    const bool bRun = DrawMatches(Matches, ChosenIndex, bUp || bDown, {ListWidth, Height});

    // The chosen one on the right
    SUI::SameLine(0.0f);
    SUI::BeginPanel("Palette.Details", {Width - ListWidth, Height}, EUISurface::Panel, false);
    const FCommandDesc* const Command = Matches.IsEmpty() ? nullptr : Matches[ChosenIndex];
    if (Command != nullptr)
    {
        DrawDetails(*Command, Width - ListWidth);
    }
    SUI::EndPanel();

    if (Command != nullptr && (bRun || SUI::IsShortcutPressed("Enter", true)))
    {
        RunChosen(*Command);
    }
    else if (SUI::IsShortcutPressed("Esc", true))
    {
        SUI::CloseDialog();
    }
    SUI::EndDialog();
}

void SCommandPalette::DrawSearch(float Width)
{
    // The search keeps the keyboard
    SUI::SetNextWidth(Width);
    if (FPalette::TakeFocus(Data))
    {
        SUI::FocusNext();
    }
    FString Query = FPalette::GetQuery(Data);
    if (SUI::SearchBox("Palette.Search", Query, "Search or run\xE2\x80\xA6"))
    {
        FPalette::SetQuery(Data, Query);
    }
    SUI::Space(4.0f);
}

bool SCommandPalette::DrawMatches(TArrayView<const FCommandDesc* const> Matches, int32 ChosenIndex, bool bScrollToChosen, FVector2 Size)
{
    bool bRun = false;
    SUI::BeginPanel("Palette.List", Size, EUISurface::Panel, false);
    for (int32 Index = 0; Index < Matches.Num(); ++Index)
    {
        if (DrawRow(*Matches[Index], Index, Index == ChosenIndex, bRun))
        {
            FPalette::Choose(Data, Matches[Index]->Id);
        }
        if (Index == ChosenIndex && bScrollToChosen)
        {
            SUI::KeepLastVisible();
        }
    }
    if (Matches.IsEmpty())
    {
        SUI::Space(16.0f);
        SUI::TextWrapped(FString::Format("No match for \"{}\".", FPalette::GetQuery(Data)), EUITone::Faint);
    }
    SUI::EndPanel();
    return bRun;
}

bool SCommandPalette::DrawRow(const FCommandDesc& Command, int32 Index, bool bChosen, bool& bRun)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const bool bCanRun = FPalette::CanRun(Editor, Command);
    const SUICanvas Canvas(FString::Format("Palette.{}", Command.Id), {SUI::GetAvailableSize().X, SUI::Scaled(24.0f)});
    const FVector2 Size = Canvas.GetSize();
    if (bChosen || Canvas.IsHovered())
    {
        Canvas.FillRect({0.0f, 0.0f}, Size, bChosen ? Colors.Accent.WithAlpha(41) : Colors.Hover, SUI::Scaled(3.0f));
    }
    else if (Index % 2 == 1)
    {
        Canvas.FillRect({0.0f, 0.0f}, Size, Colors.RowAlt);
    }
    const float Padding = SUI::Scaled(8.0f);
    const float TextHeight = SUI::GetLineHeight(EUIFont::Text);
    const float SmallHeight = SUI::GetLineHeight(EUIFont::Small);
    const float MonoHeight = SUI::GetLineHeight(EUIFont::MonoSmall);

    // The key at the end, then the category before it
    float Right = Size.X - Padding;
    if (!Command.Shortcut.IsEmpty())
    {
        const SUIFontScope Font(EUIFont::MonoSmall);
        const float KeyWidth = SUI::MeasureText(Command.Shortcut, EUIFont::MonoSmall);
        Canvas.Text({Right - KeyWidth, (Size.Y - MonoHeight) * 0.5f}, Command.Shortcut, Colors.TextMuted);
        Right -= KeyWidth + SUI::Scaled(10.0f);
    }
    {
        const SUIFontScope Font(EUIFont::Small);
        const float CategoryWidth = SUI::MeasureText(Command.Category, EUIFont::Small);
        Canvas.Text({Right - CategoryWidth, (Size.Y - SmallHeight) * 0.5f}, Command.Category, Colors.TextFaint);
        Right -= CategoryWidth + SUI::Scaled(10.0f);
    }

    // The title, faint when the command cannot run now
    Canvas.TextInBox({Padding, (Size.Y - TextHeight) * 0.5f}, {Right, (Size.Y + TextHeight) * 0.5f}, Command.Title,
        bCanRun ? Colors.Text : Colors.TextFaint);
    if (Canvas.WasDoubleClicked())
    {
        bRun = true;
    }
    return Canvas.WasClicked();
}

void SCommandPalette::DrawDetails(const FCommandDesc& Command, float Width)
{
    // The title, what it does, and why it cannot run now
    SUI::TextInFont(Command.Title, EUIFont::Strong);
    SUI::TextWrapped(Command.Description, EUITone::Muted);
    if (const FString Reason = FPalette::GetUnavailableReason(Editor, Command); !Reason.IsEmpty())
    {
        SUI::TextInFont(Reason, EUIFont::Small, EUITone::Warning);
    }

    // The values it needs, then Run
    if (!Command.Inputs.IsEmpty())
    {
        FString Inputs = FPalette::GetInputs(Data, Command);
        SUI::SectionLabel("Inputs");
        SUI::SetNextWidth(Width - SUI::Scaled(24.0f));
        if (SUI::TextField(
                "Palette.Inputs", Inputs, MCommands::GetUsage(Command).Mid(Command.Id.Len()).TrimStartAndEnd()))
        {
            FPalette::SetInputs(Data, Inputs);
        }
    }
    SUI::Space(6.0f);
    const SUIDisabledScope Disabled(!FPalette::CanRun(Editor, Command));
    if (SUI::Button("Run", EUIButton::Primary))
    {
        RunChosen(Command);
    }
}

void SCommandPalette::RunChosen(const FCommandDesc& Command)
{
    // The palette closes, then says what the command did
    SUI::CloseDialog();
    SMenuList::Notify(FPalette::Run(Data, Editor, Command));
}
