#include "CommandPalette.h"

#include "Commands.h"
#include "Editor.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"

// The id of the palette's dialog
static constexpr FStringView PaletteId = "CommandPalette";

SCommandPalette::SCommandPalette(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SCommandPalette::Open()
{
    bOpenNext = true;
}

void SCommandPalette::Draw()
{
    if (bOpenNext)
    {
        bOpenNext = false;
        bFocusSearch = true;
        Query.Clear();
        Chosen.Clear();
        SUI::OpenConfirm(PaletteId);
    }
    if (!SUI::BeginDialog(PaletteId))
    {
        return;
    }

    // The search, which keeps the keyboard; the arrows choose and Enter runs
    const TArray<const FCommandDesc*> Matches = FindMatches();
    int32 ChosenIndex = 0;
    for (int32 Index = 0; Index < Matches.Num(); ++Index)
    {
        ChosenIndex = Matches[Index]->Id == Chosen ? Index : ChosenIndex;
    }
    const bool bDown = SUI::IsShortcutPressed("Down", true);
    const bool bUp = SUI::IsShortcutPressed("Up", true);
    if (!Matches.IsEmpty())
    {
        ChosenIndex = FMath::Clamp(ChosenIndex + (bDown ? 1 : 0) - (bUp ? 1 : 0), 0, Matches.Num() - 1);
        Chosen = Matches[ChosenIndex]->Id;
    }

    const float Width = SUI::Scaled(780.0f);
    const float KeysWidth = SUI::MeasureText("\xE2\x86\x91\xE2\x86\x93 Enter", EUIFont::MonoSmall) + SUI::Scaled(14.0f);
    SUI::SetNextWidth(Width - KeysWidth - SUI::GetItemSpacing().X);
    if (bFocusSearch)
    {
        SUI::FocusNext();
        bFocusSearch = false;
    }
    (void)SUI::SearchBox("Palette.Search", Query, "Type a command, e.g. create, play, rename\xE2\x80\xA6");
    SUI::SameLine();
    SUI::Tag("\xE2\x86\x91\xE2\x86\x93 Enter", EUITone::Muted);
    SUI::Space(4.0f);

    // The matches on the left
    const float Height = SUI::Scaled(380.0f);
    const float ListWidth = SUI::Scaled(340.0f);
    bool bRun = false;
    SUI::BeginPanel("Palette.List", {ListWidth, Height}, EUISurface::Panel, false);
    for (int32 Index = 0; Index < Matches.Num(); ++Index)
    {
        if (DrawRow(*Matches[Index], Index == ChosenIndex, bRun))
        {
            Chosen = Matches[Index]->Id;
        }
        if (Index == ChosenIndex && (bUp || bDown))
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

TArray<const FCommandDesc*> SCommandPalette::FindMatches() const
{
    // Every word of the search must appear in the title, the id or the category
    const TArray<FString> Words = Query.Split(" ", true);
    TArray<const FCommandDesc*> Matches;
    for (const FCommandDesc& Command : Editor.GetCommands().GetCommands())
    {
        const FString Text = FString::Format("{} {} {}", Command.Title, Command.Id, Command.Category);
        bool bMatches = true;
        for (const FString& Word : Words)
        {
            bMatches = bMatches && Text.Contains(Word, ECaseSensitivity::Insensitive);
        }
        if (bMatches)
        {
            Matches.Add(&Command);
        }
    }
    return Matches;
}

bool SCommandPalette::DrawRow(const FCommandDesc& Command, bool bChosen, bool& bRun)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const bool bCanRun = Editor.GetCommands().CanRun(Command.Id);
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
        Canvas.Text({Padding, Top + (TextHeight - SmallHeight) * 0.5f}, Command.Category, SUI::GetStyle().GetToneColor(GetCategoryTone(Command.Category)).WithAlpha(Alpha));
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
            Canvas.StrokeRect({Right - ChipWidth, ChipTop}, {Right, ChipTop + MonoHeight + SUI::Scaled(2.0f)}, Colors.ControlLine, 1.0f, SUI::Scaled(3.0f));
            Canvas.Text({Right - ChipWidth + SUI::Scaled(5.0f), ChipTop + SUI::Scaled(1.0f)}, Command.Shortcut, Colors.TextMuted.WithAlpha(Alpha));
            Right -= ChipWidth + SUI::Scaled(6.0f);
        }
    }
    if (Command.bDestructive)
    {
        const SUIFontScope Font(EUIFont::Small);
        const float ChipWidth = SUI::MeasureText("deletes", EUIFont::Small) + SUI::Scaled(10.0f);
        const float ChipTop = (Size.Y - SmallHeight - SUI::Scaled(2.0f)) * 0.5f;
        Canvas.FillRect({Right - ChipWidth, ChipTop}, {Right, ChipTop + SmallHeight + SUI::Scaled(2.0f)}, Colors.ChipError, SUI::Scaled(3.0f));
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
    SUI::Badge(Command.bUndoable ? FStringView("undoable") : FStringView("no document change"), Command.bUndoable ? EUITone::Ok : EUITone::Muted);
    SUI::TextWrapped(Command.Description, EUITone::Muted);
    if (!Editor.GetCommands().CanRun(Command.Id))
    {
        SUI::TextInFont(Editor.IsPlaying() && Command.bUndoable ? "Not while the game plays: Stop first." : "Not available now.", EUIFont::Small, EUITone::Warning);
    }

    SUI::Space(4.0f);
    SUI::SectionLabel("Schema");
    const float SchemaHeight = SUI::Scaled(150.0f);
    SUI::BeginPanel("Palette.Schema", {Width - SUI::Scaled(24.0f), SchemaHeight}, EUISurface::Base, true);
    SUI::TextInFont(MakeSchema(Command), EUIFont::MonoSmall, EUITone::Muted);
    SUI::EndPanel();

    // The inputs, then the same line for the console
    if (InputsFor != Command.Id)
    {
        Inputs = MakeInputTemplate(Command);
        InputsFor = Command.Id;
    }
    if (!Command.Inputs.IsEmpty())
    {
        SUI::SectionLabel("Inputs");
        SUI::SetNextWidth(Width - SUI::Scaled(24.0f));
        (void)SUI::TextField("Palette.Inputs", Inputs, "--name=value");
    }
    SUI::CommandLine(Inputs.IsEmpty() ? FString(Command.Id) : FString::Format("{} {}", Command.Id, Inputs));

    SUI::Space(6.0f);
    {
        const SUIDisabledScope Disabled(!Editor.GetCommands().CanRun(Command.Id));
        if (SUI::Button("Run", EUIButton::Primary))
        {
            RunChosen(Command);
        }
    }
    SUI::SameLine();
    SUI::TextInFont(Command.bUndoable ? "Runs on the selection when no entity is named, and lands in History" : "Runs at once", EUIFont::Small, EUITone::Faint);
}

void SCommandPalette::RunChosen(const FCommandDesc& Command)
{
    // The typed inputs read as the console reads them
    const FString Id = Command.Id;
    const TArray<FString> Words = Inputs.Split(" ", true);
    const TResult<FCommandArguments> Arguments = FCommandArguments::Parse(Words);
    SUI::CloseDialog();
    if (Arguments.IsError())
    {
        SUI::Notify(EUINotify::Warning, Arguments.GetError().Message);
        return;
    }

    // An input left waiting for its value counts as not given
    FCommandArguments Given;
    for (const FCommandArgument& Argument : Arguments->GetValues())
    {
        if (!Argument.Value.IsEmpty())
        {
            Given.Set(Argument.Name, Argument.Value);
        }
    }
    if (const TOptional<FCommandResult> Result = Editor.RunCommand(Id, Given); Result.IsSet() && !Result->Message.IsEmpty())
    {
        SUI::Notify(EUINotify::Success, Result->Message);
    }
}

EUITone SCommandPalette::GetCategoryTone(FStringView Category)
{
    if (Category == "Entity")
    {
        return EUITone::Accent;
    }
    if (Category == "Property" || Category == "Component")
    {
        return EUITone::Prefab;
    }
    if (Category == "Play")
    {
        return EUITone::Warning;
    }
    return EUITone::Muted;
}

FString SCommandPalette::MakeSchema(const FCommandDesc& Command)
{
    int32 NameWidth = 0;
    for (const FCommandInput& Input : Command.Inputs)
    {
        NameWidth = FMath::Max(NameWidth, Input.Name.Len());
    }
    FString Schema = FString::Format("{{\n  \"command\": \"{}\",\n  \"inputs\": {{", Command.Id);
    for (int32 Index = 0; Index < Command.Inputs.Num(); ++Index)
    {
        const FCommandInput& Input = Command.Inputs[Index];
        Schema.Append(FString::Format("\n    \"{}\": {:{}}{{ \"type\": \"{}\"{} }}{}", Input.Name, "", NameWidth - Input.Name.Len(), Input.Type, Input.bRequired ? ", \"required\": true" : "", Index + 1 < Command.Inputs.Num() ? "," : ""));
    }
    Schema.Append(Command.Inputs.IsEmpty() ? FStringView("},") : FStringView("\n  },"));
    Schema.Append(FString::Format("\n  \"undoable\": {}\n}}", Command.bUndoable ? "true" : "false"));
    return Schema;
}

FString SCommandPalette::MakeInputTemplate(const FCommandDesc& Command)
{
    FString Template;
    for (const FCommandInput& Input : Command.Inputs)
    {
        if (Input.bRequired)
        {
            Template.Append(Template.IsEmpty() ? FStringView() : FStringView(" "));
            Template.Append(FString::Format("--{}=", Input.Name));
        }
    }
    return Template;
}
