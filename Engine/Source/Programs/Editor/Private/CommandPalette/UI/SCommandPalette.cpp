#include "CommandPalette/UI/SCommandPalette.h"

#include "CommandPalette/Library/FPalette.h"
#include "Commands/MCommands.h"
#include "Common/UI/SMenuList.h"
#include "MEditor.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

// The id of the palette's dialog
static constexpr FStringView PaletteId = "CommandPalette";

SCommandPalette::SCommandPalette(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SCommandPalette::Open()
{
    FPalette::RequestOpen(Data);
}

void SCommandPalette::Draw()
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
    const float KeysWidth = SUI::MeasureText("\xE2\x86\x91\xE2\x86\x93 Enter", EUIFont::MonoSmall) + SUI::Scaled(14.0f);
    SUI::SetNextWidth(Width - KeysWidth - SUI::GetItemSpacing().X);
    if (FPalette::TakeFocus(Data))
    {
        SUI::FocusNext();
    }
    FString Query = FPalette::GetQuery(Data);
    if (SUI::SearchBox("Palette.Search", Query, "Type a command, e.g. create, play, rename\xE2\x80\xA6"))
    {
        FPalette::SetQuery(Data, Query);
    }
    SUI::SameLine();
    SUI::Tag("\xE2\x86\x91\xE2\x86\x93 Enter", EUITone::Muted);
    SUI::Space(4.0f);
}

bool SCommandPalette::DrawMatches(TArrayView<const FCommandDesc* const> Matches, int32 ChosenIndex, bool bScrollToChosen, FVector2 Size)
{
    bool bRun = false;
    SUI::BeginPanel("Palette.List", Size, EUISurface::Panel, false);
    for (int32 Index = 0; Index < Matches.Num(); ++Index)
    {
        if (DrawRow(*Matches[Index], Index == ChosenIndex, bRun))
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
        SUI::TextWrapped("No command matches. The console's help lists them all.", EUITone::Faint);
    }
    SUI::EndPanel();
    return bRun;
}

bool SCommandPalette::DrawRow(const FCommandDesc& Command, bool bChosen, bool& bRun)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const bool bCanRun = FPalette::CanRun(Editor, Command);
    const SUICanvas Canvas(FString::Format("Palette.{}", Command.Id), {SUI::GetAvailableSize().X, SUI::Scaled(36.0f)});
    const FVector2 Size = Canvas.GetSize();
    if (bChosen || Canvas.IsHovered())
    {
        Canvas.FillRect({0.0f, 0.0f}, Size, bChosen ? Colors.Accent.WithAlpha(41) : Colors.Hover, SUI::Scaled(3.0f));
    }
    const uint8 Alpha = bCanRun ? 255 : 120;
    const float Padding = SUI::Scaled(8.0f);
    const float SmallHeight = SUI::GetLineHeight(EUIFont::Small);
    const float TextHeight = SUI::GetLineHeight(EUIFont::Text);
    const float MonoHeight = SUI::GetLineHeight(EUIFont::MonoSmall);
    const float Top = (Size.Y - TextHeight - MonoHeight) * 0.5f;

    // The category, then the title over the id
    {
        const SUIFontScope Font(EUIFont::Small);
        Canvas.Text({Padding, Top + (TextHeight - SmallHeight) * 0.5f}, Command.Category,
            FUIStyles::GetToneColor(SUI::GetStyle(), FPalette::GetCategoryTone(Command.Category)).WithAlpha(Alpha));
    }
    const float TitleX = Padding + SUI::Scaled(76.0f);

    // At the end: "deletes" for destructive commands, and the shortcut
    float Right = Size.X - Padding;
    {
        const SUIFontScope Font(EUIFont::MonoSmall);
        if (!Command.Shortcut.IsEmpty())
        {
            const float ChipWidth = SUI::MeasureText(Command.Shortcut, EUIFont::MonoSmall) + SUI::Scaled(10.0f);
            const float ChipTop = (Size.Y - MonoHeight - SUI::Scaled(2.0f)) * 0.5f;
            Canvas.StrokeRect({Right - ChipWidth, ChipTop}, {Right, ChipTop + MonoHeight + SUI::Scaled(2.0f)},
                Colors.ControlLine, 1.0f, SUI::Scaled(3.0f));
            Canvas.Text({Right - ChipWidth + SUI::Scaled(5.0f), ChipTop + SUI::Scaled(1.0f)}, Command.Shortcut,
                Colors.TextMuted.WithAlpha(Alpha));
            Right -= ChipWidth + SUI::Scaled(6.0f);
        }
    }
    if (Command.bDestructive)
    {
        const SUIFontScope Font(EUIFont::Small);
        const float ChipWidth = SUI::MeasureText("deletes", EUIFont::Small) + SUI::Scaled(10.0f);
        const float ChipTop = (Size.Y - SmallHeight - SUI::Scaled(2.0f)) * 0.5f;
        Canvas.FillRect({Right - ChipWidth, ChipTop}, {Right, ChipTop + SmallHeight + SUI::Scaled(2.0f)},
            Colors.ChipError, SUI::Scaled(3.0f));
        Canvas.Text({Right - ChipWidth + SUI::Scaled(5.0f), ChipTop + SUI::Scaled(1.0f)}, "deletes", Colors.ChipErrorText.WithAlpha(Alpha));
        Right -= ChipWidth + SUI::Scaled(6.0f);
    }
    Canvas.TextInBox({TitleX, Top}, {Right, Top + TextHeight}, Command.Title, Colors.Text.WithAlpha(Alpha));
    {
        const SUIFontScope Font(EUIFont::MonoSmall);
        Canvas.TextInBox({TitleX, Top + TextHeight}, {Right, Top + TextHeight + MonoHeight}, Command.Id, Colors.TextFaint.WithAlpha(Alpha));
    }
    if (Canvas.WasDoubleClicked())
    {
        bRun = true;
    }
    return Canvas.WasClicked();
}

void SCommandPalette::DrawDetails(const FCommandDesc& Command, float Width)
{
    // The title and whether it changes the world
    SUI::TextInFont(Command.Title, EUIFont::Strong);
    SUI::SameLine();
    SUI::Badge(FPalette::GetChangeLabel(Command), FPalette::GetChangeTone(Command));
    SUI::TextWrapped(Command.Description, EUITone::Muted);
    if (const FString Reason = FPalette::GetUnavailableReason(Editor, Command); !Reason.IsEmpty())
    {
        SUI::TextInFont(Reason, EUIFont::Small, EUITone::Warning);
    }

    SUI::Space(4.0f);
    SUI::SectionLabel("Schema");
    const float SchemaHeight = SUI::Scaled(150.0f);
    SUI::BeginPanel("Palette.Schema", {Width - SUI::Scaled(24.0f), SchemaHeight}, EUISurface::Base, true);
    SUI::TextInFont(FPalette::MakeSchema(Command), EUIFont::MonoSmall, EUITone::Muted);
    SUI::EndPanel();

    // The inputs, then the same line for the console
    FString Inputs = FPalette::GetInputs(Data, Command);
    if (!Command.Inputs.IsEmpty())
    {
        SUI::SectionLabel("Inputs");
        SUI::SetNextWidth(Width - SUI::Scaled(24.0f));
        if (SUI::TextField(
                "Palette.Inputs", Inputs, MCommands::GetUsage(Command).Mid(Command.Id.Len()).TrimStartAndEnd()))
        {
            FPalette::SetInputs(Data, Inputs);
        }
    }
    SUI::CommandLine(FPalette::MakeLine(Data, Command));

    SUI::Space(6.0f);
    {
        const SUIDisabledScope Disabled(!FPalette::CanRun(Editor, Command));
        if (SUI::Button("Run", EUIButton::Primary))
        {
            RunChosen(Command);
        }
    }
    SUI::SameLine();
    SUI::TextInFont(FPalette::GetRunNote(Command), EUIFont::Small, EUITone::Faint);
}

void SCommandPalette::RunChosen(const FCommandDesc& Command)
{
    // The palette closes, then says what the command did
    SUI::CloseDialog();
    SMenuList::Notify(FPalette::Run(Data, Editor, Command));
}
