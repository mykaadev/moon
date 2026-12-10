#include "CommandPalette/Library/FPalette.h"

#include "Commands/MCommands.h"
#include "MEditor.h"

bool FPalette::TakeOpenRequest(FPaletteData& Data)
{
    if (!Data.bOpenNext)
    {
        return false;
    }
    Data.bOpenNext = false;
    Data.bFocusSearch = true;
    Data.Query.Clear();
    Data.Chosen.Clear();
    return true;
}

bool FPalette::TakeFocus(FPaletteData& Data)
{
    const bool bFocus = Data.bFocusSearch;
    Data.bFocusSearch = false;
    return bFocus;
}

TArray<const FCommandDesc*> FPalette::FindMatches(const FPaletteData& Data, MEditor& Editor)
{
    // Every word of the search must appear in the title, the id or the category
    const TArray<FString> Words = Data.Query.Split(" ", true);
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

int32 FPalette::Choose(FPaletteData& Data, TArrayView<const FCommandDesc* const> Matches, int32 Step)
{
    int32 Index = 0;
    for (int32 Match = 0; Match < Matches.Num(); ++Match)
    {
        Index = Matches[Match]->Id == Data.Chosen ? Match : Index;
    }
    if (Matches.IsEmpty())
    {
        return 0;
    }
    Index = FMath::Clamp(Index + Step, 0, Matches.Num() - 1);
    Data.Chosen = Matches[Index]->Id;
    return Index;
}

const FString& FPalette::GetInputs(FPaletteData& Data, const FCommandDesc& Command)
{
    // Each required input, waiting for its value
    if (Data.InputsFor != Command.Id)
    {
        Data.Inputs.Clear();
        for (const FCommandInput& Input : Command.Inputs)
        {
            if (Input.bRequired)
            {
                Data.Inputs.Append(Data.Inputs.IsEmpty() ? FStringView() : FStringView(" "));
                Data.Inputs.Append(FString::Format("--{}=", Input.Name));
            }
        }
        Data.InputsFor = Command.Id;
    }
    return Data.Inputs;
}

FString FPalette::MakeLine(const FPaletteData& Data, const FCommandDesc& Command)
{
    return Data.Inputs.IsEmpty() || Data.InputsFor != Command.Id ? FString(Command.Id) : FString::Format("{} {}", Command.Id, Data.Inputs);
}

FString FPalette::MakeSchema(const FCommandDesc& Command)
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
        Schema.Append(FString::Format("\n    \"{}\": {:{}}{{ \"type\": \"{}\"{} }}{}", Input.Name, "",
            NameWidth - Input.Name.Len(), Input.Type, Input.bRequired ? ", \"required\": true" : "",
            Index + 1 < Command.Inputs.Num() ? "," : ""));
    }
    Schema.Append(Command.Inputs.IsEmpty() ? FStringView("},") : FStringView("\n  },"));
    Schema.Append(FString::Format("\n  \"undoable\": {}\n}}", Command.bUndoable ? "true" : "false"));
    return Schema;
}

bool FPalette::CanRun(MEditor& Editor, const FCommandDesc& Command)
{
    return Editor.GetCommands().CanRun(Command.Id);
}

FRunResult FPalette::Run(const FPaletteData& Data, MEditor& Editor, const FCommandDesc& Command)
{
    // The typed inputs read as the console reads them
    const FString Id = Command.Id;
    const TArray<FString> Words = Data.InputsFor == Id ? Data.Inputs.Split(" ", true) : TArray<FString>();
    const TResult<MCommandArguments> Arguments = MCommandArguments::Parse(Words, Command);
    if (Arguments.IsError())
    {
        return {.Message = Arguments.GetError().Message, .Kind = EUINotify::Warning};
    }
    MCommandArguments Given;
    for (const FCommandArgument& Argument : Arguments->GetValues())
    {
        if (!Argument.Value.IsEmpty())
        {
            Given.Set(Argument.Name, Argument.Value);
        }
    }
    const TOptional<FCommandResult> Result = Editor.RunCommand(Id, Given);
    return {.Message = Result.IsSet() ? Result->Message : FString(), .Kind = EUINotify::Success};
}

FString FPalette::GetUnavailableReason(MEditor& Editor, const FCommandDesc& Command)
{
    if (Editor.GetCommands().CanRun(Command.Id))
    {
        return {};
    }
    return FString(Editor.IsPlaying() && Command.bUndoable ? FStringView("Not while the game plays: Stop first.")
                                                           : FStringView("Not available now."));
}

FStringView FPalette::GetChangeLabel(const FCommandDesc& Command)
{
    return Command.bUndoable ? FStringView("undoable") : FStringView("no document change");
}

EUITone FPalette::GetChangeTone(const FCommandDesc& Command)
{
    return Command.bUndoable ? EUITone::Ok : EUITone::Muted;
}

FStringView FPalette::GetRunNote(const FCommandDesc& Command)
{
    return Command.bUndoable ? FStringView("Runs on the selection when no entity is named, and lands in History")
                             : FStringView("Runs at once");
}

EUITone FPalette::GetCategoryTone(FStringView Category)
{
    if (Category == "Entity")
    {
        return EUITone::Accent;
    }
    if (Category == "Property" || Category == "Component")
    {
        return EUITone::Prefab;
    }
    return Category == "Play" ? EUITone::Warning : EUITone::Muted;
}
