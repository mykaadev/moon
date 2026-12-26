#include "Application/Console/Objects/MConsole.h"

#include "Core/Commands/Libraries/LCommandTablesLibrary.h"
#include "Core/Math/Libraries/LMathLibrary.h"

static constexpr FLogCategory LogConsole = FLogCategory("Console");

MConsole::MConsole(MSettingRegistry& InSettings)
    : Settings(InSettings)
{
    RegisterOwnCommands();
}

void MConsole::RegisterCommand(FConsoleCommandDesc Desc)
{
    const FString Key = Desc.Name.ToLower();
    ENGINE_CHECKF(!Key.IsEmpty() && Commands.Find(Key) == nullptr, "A console command named '{}' is already registered, or the name is empty.", Desc.Name);
    ENGINE_CHECKF(static_cast<bool>(Desc.Run), "The console command '{}' has nothing to run.", Desc.Name);
    Commands.Add(Key, MoveTemp(Desc));
}

void MConsole::UnregisterCommand(FStringView Name)
{
    Commands.Remove(FString(Name).ToLower());
}

void MConsole::Execute(FStringView Line)
{
    const FString Text = FString(FStringView(Line).TrimStartAndEnd());
    if (Text.IsEmpty())
    {
        return;
    }
    History.Remove(Text);
    History.Insert(Text, 0);
    while (History.Num() > MaxHistory)
    {
        History.RemoveAt(History.Num() - 1);
    }
    RunText(Text);
}

TResult<FCommandResult> MConsole::Run(FStringView Line)
{
    const FString Text = FString(Line.TrimStartAndEnd());
    if (Text.IsEmpty())
    {
        return MakeError("There is no line to run.");
    }
    const uint64 Before = PrintCount;
    const int32 Others = Followed.Num();
    RunText(Text);

    // The line itself is printed too, and a line may have removed the output
    TArray<FString> Said;
    bool bFailed = false;
    const int32 Printed = static_cast<int32>(LMathLibrary::Min(PrintCount - Before, static_cast<uint64>(Lines.Num())));
    for (int32 Index = Lines.Num() - Printed; Index < Lines.Num(); ++Index)
    {
        if (Lines[Index].Tone != EConsoleTone::Input)
        {
            Said.Add(Lines[Index].Text);
            bFailed = bFailed || Lines[Index].Tone == EConsoleTone::Error;
        }
    }
    if (bFailed)
    {
        return MakeError("{}", FString::Join(Said, "\n"));
    }
    FCommandResult Result(FString::Join(Said, "\n"));
    if (Followed.Num() == Others)
    {
        return Result;
    }

    // Who asked follows what goes on, in place of the console
    TArray<TFunction<TOptional<TResult<FCommandResult>>()>> Mine;
    while (Followed.Num() > Others)
    {
        Mine.Add(MoveTemp(Followed[Others]));
        Followed.RemoveAt(Others);
    }
    Result.Later = [Mine = MoveTemp(Mine), Said = MoveTemp(Said), Next = 0]() mutable -> TOptional<TResult<FCommandResult>>
    {
        while (Next < Mine.Num())
        {
            const TOptional<TResult<FCommandResult>> Ended = Mine[Next]();
            if (!Ended.IsSet() || (*Ended).IsError())
            {
                return Ended;
            }
            ++Next;
            if (const FString Answer = LCommandTablesLibrary::GetText(*(*Ended)); !Answer.IsEmpty())
            {
                Said.Add(Answer);
            }
        }
        return TResult<FCommandResult>(FCommandResult(FString::Join(Said, "\n")));
    };
    return Result;
}

void MConsole::RunText(const FString& Text)
{
    Print(FString::Format("\xE2\x80\xBA {}", Text), EConsoleTone::Input);
    const TArray<FString> Words = Text.Split(" ", true);

    // A setting: its name shows it, its name and a value changes it for the session
    if (const TOptional<FSettingInfo> Setting = Settings.FindSetting(Words[0]))
    {
        if (Words.Num() == 1)
        {
            PrintSetting(Setting.GetValue());
            return;
        }
        const FString Value = FString(FStringView(Text).RightChop(Words[0].Len()).TrimStartAndEnd());
        if (const TResult<void> Set = Settings.SetValue(Setting->Name, Value, ESettingLayer::Console); Set.IsError())
        {
            // A setting read at start is a rule, not a mistake, so the answer is a warning
            Print(Set.GetError().Message, Setting->bReadOnly ? EConsoleTone::Warning : EConsoleTone::Error);
            return;
        }
        Print(FString::Format("{} = {}", Setting->Name, Settings.FindSetting(Setting->Name)->Value), EConsoleTone::Success);
        return;
    }

    int32 NameWordCount = 0;
    const FConsoleCommandDesc* const Command = FindCommand(Words, NameWordCount);
    if (Command == nullptr)
    {
        Print(FString::Format("Unknown command: {}. Type help.", Words[0]), EConsoleTone::Error);
        return;
    }
#if ENGINE_BUILD_SHIPPING
    if (Command->bCheat)
    {
        Print(FString::Format("{} is a cheat, and Shipping builds have no cheats.", Command->Name), EConsoleTone::Error);
        return;
    }
#endif

    // The command may unregister itself, so it runs from a copy
    const TFunction<void(MConsole&, TArrayView<const FString>)> Run = Command->Run;
    Run(*this, TArrayView<const FString>(Words.GetData() + NameWordCount, Words.Num() - NameWordCount));
}

void MConsole::Follow(const FCommandResult& Result)
{
    if (Result.Later)
    {
        Followed.Add(Result.Later);
    }
}

void MConsole::Update()
{
    for (int32 Index = 0; Index < Followed.Num();)
    {
        const TOptional<TResult<FCommandResult>> Ended = Followed[Index]();
        if (!Ended.IsSet())
        {
            ++Index;
            continue;
        }
        Followed.RemoveAt(Index);
        const TResult<FCommandResult>& Result = Ended.GetValue();
        if (Result.IsError())
        {
            Print(Result.GetError().Message, EConsoleTone::Error);
        }
        else if (const FString Text = LCommandTablesLibrary::GetText(*Result); !Text.IsEmpty())
        {
            Print(Text, EConsoleTone::Success);
        }
    }
}

void MConsole::Print(FStringView Text, EConsoleTone Tone)
{
    // The Output Log shows the answers too, as the console has no window of its own
    LLogLibrary::Info(LogConsole, "{}", Text);
    Lines.Add(FConsoleLine(FString(Text), Tone));
    ++PrintCount;
    while (Lines.Num() > MaxLines)
    {
        Lines.RemoveAt(0);
    }
}

void MConsole::Clear()
{
    Lines.Clear();
}

TArray<FConsoleSuggestion> MConsole::GetSuggestions(FStringView Text, int32 MaxCount) const
{
    TArray<FConsoleSuggestion> Suggestions;
    // Leading spaces do not count; a space after the first word ends the suggestions
    int32 Start = 0;
    while (Start < Text.Len() && Text[Start] == ' ')
    {
        ++Start;
    }
    const FString Query = FString(Text.RightChop(Start)).ToLower();
    if (Query.IsEmpty() || Query.Contains(" "))
    {
        return Suggestions;
    }

    for (const FConsoleCommandDesc* const Command : GetCommands())
    {
        if (Suggestions.Num() < MaxCount && Command->Name.ToLower().StartsWith(Query))
        {
            FConsoleSuggestion Suggestion;
            Suggestion.Label = Command->Arguments.IsEmpty() ? Command->Name : FString::Format("{} {}", Command->Name, Command->Arguments);
            Suggestion.Completion = Command->Arguments.IsEmpty() ? Command->Name : FString::Format("{} ", Command->Name);
            Suggestion.Type = "command";
            Suggestion.Description = Command->Description;
            Suggestions.Add(MoveTemp(Suggestion));
        }
    }
    for (const FSettingInfo& Setting : Settings.GetSettings())
    {
        const FString Name = Setting.Name.ToLower();
        if (Suggestions.Num() < MaxCount && (Name.StartsWith(Query) || Name.Contains(FString::Format(".{}", Query))))
        {
            FConsoleSuggestion Suggestion;
            Suggestion.Label = Setting.Name;
            Suggestion.Completion = FString::Format("{} ", Setting.Name);
            Suggestion.Type = FString(GetTypeName(Setting.Type));
            Suggestion.Value = Setting.Value;
            Suggestion.Description = Setting.Description;
            Suggestions.Add(MoveTemp(Suggestion));
        }
    }
    return Suggestions;
}

TArray<const FConsoleCommandDesc*> MConsole::GetCommands() const
{
    TArray<const FConsoleCommandDesc*> Sorted;
    for (const auto& [Key, Command] : Commands)
    {
        Sorted.Add(&Command);
    }
    Sorted.Sort([](const FConsoleCommandDesc* Left, const FConsoleCommandDesc* Right)
    {
        return Left->Name.ToLower() < Right->Name.ToLower();
    });
    return Sorted;
}

void MConsole::RegisterOwnCommands()
{
    FConsoleCommandDesc HelpCommand;
    HelpCommand.Name = "help";
    HelpCommand.Description = "List the commands";
    HelpCommand.Run = &ListCommands;
    RegisterCommand(MoveTemp(HelpCommand));

    FConsoleCommandDesc SettingsCommand;
    SettingsCommand.Name = "cvars";
    SettingsCommand.Arguments = "<prefix>";
    SettingsCommand.Description = "List the settings, or those whose names start with the prefix";
    SettingsCommand.Run = &ListSettings;
    RegisterCommand(MoveTemp(SettingsCommand));

    FConsoleCommandDesc ResetCommand;
    ResetCommand.Name = "reset";
    ResetCommand.Arguments = "<setting>";
    ResetCommand.Description = "Undo the console's change to a setting";
    ResetCommand.Run = &ResetSetting;
    RegisterCommand(MoveTemp(ResetCommand));

    FConsoleCommandDesc ClearCommand;
    ClearCommand.Name = "clear";
    ClearCommand.Description = "Remove the console's output";
    ClearCommand.Run = &ClearOutput;
    RegisterCommand(MoveTemp(ClearCommand));
}

void MConsole::ListCommands(MConsole& Console, TArrayView<const FString>)
{
    TArray<FString> Names;
    for (const FConsoleCommandDesc* const Command : Console.GetCommands())
    {
        Names.Add(Command->Name);
    }
    Console.Print(FString::Format("Commands: {}.", FString::Join(Names, ", ")));
    Console.Print("Variables: type a name to read it, or a name and a value to set it. Try cvars r.", EConsoleTone::Muted);
}

void MConsole::ListSettings(MConsole& Console, TArrayView<const FString> Arguments)
{
    const FString Prefix = Arguments.IsEmpty() ? FString() : Arguments[0];
    int32 Count = 0;
    for (const FSettingInfo& Setting : Console.Settings.GetSettings())
    {
        if (Setting.Name.StartsWith(Prefix, ECaseSensitivity::Insensitive))
        {
            Console.Print(FString::Format("{:<24} {:<12} {}", Setting.Name, Setting.Value, Setting.Description), EConsoleTone::Muted);
            ++Count;
        }
    }
    if (Count == 0)
    {
        Console.Print(FString::Format("No setting starts with '{}'.", Prefix), EConsoleTone::Warning);
    }
}

void MConsole::ResetSetting(MConsole& Console, TArrayView<const FString> Arguments)
{
    const TOptional<FSettingInfo> Setting = Arguments.IsEmpty() ? TOptional<FSettingInfo>() : Console.Settings.FindSetting(Arguments[0]);
    if (!Setting.IsSet())
    {
        Console.Print("reset needs the name of a setting, such as reset r.VSync.", EConsoleTone::Error);
        return;
    }
    Console.Settings.ResetValue(Setting->Name, ESettingLayer::Console);
    const FSettingInfo After = Console.Settings.FindSetting(Setting->Name).GetValue();
    Console.Print(FString::Format("{} = {}, from the {} layer", After.Name, After.Value, MSettingRegistry::GetLayerName(After.Source)), EConsoleTone::Success);
}

void MConsole::ClearOutput(MConsole& Console, TArrayView<const FString>)
{
    Console.Clear();
}

const FConsoleCommandDesc* MConsole::FindCommand(TArrayView<const FString> Words, int32& NameWordCount) const
{
    const FConsoleCommandDesc* Best = nullptr;
    NameWordCount = 0;
    for (const auto& [Key, Command] : Commands)
    {
        const TArray<FString> NameWords = Command.Name.Split(" ", true);
        if (NameWords.Num() > Words.Num() || NameWords.Num() <= NameWordCount)
        {
            continue;
        }
        bool bMatches = true;
        for (int32 Index = 0; Index < NameWords.Num() && bMatches; ++Index)
        {
            bMatches = NameWords[Index].Equals(Words[Index], ECaseSensitivity::Insensitive);
        }
        if (bMatches)
        {
            Best = &Command;
            NameWordCount = NameWords.Num();
        }
    }
    return Best;
}

void MConsole::PrintSetting(const FSettingInfo& Info)
{
    FString Notes = FString::Format("default {}, from the {} layer", Info.DefaultValue, MSettingRegistry::GetLayerName(Info.Source));
    if (Info.bReadOnly)
    {
        Notes += ", read at start";
    }
    if (Info.bCheat)
    {
        Notes += ", cheat";
    }
    Print(FString::Format("{} = {}   ({})", Info.Name, Info.Value, Notes));
    if (!Info.Description.IsEmpty())
    {
        Print(Info.Description, EConsoleTone::Muted);
    }
}

FStringView MConsole::GetTypeName(ESettingType Type)
{
    switch (Type)
    {
    case ESettingType::Bool:  return "bool";
    case ESettingType::Int:   return "int";
    case ESettingType::Float: return "float";
    case ESettingType::Text:  return "text";
    }
    return "text";
}
