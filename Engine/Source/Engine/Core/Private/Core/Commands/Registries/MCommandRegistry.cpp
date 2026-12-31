#include "Core/Commands/Registries/MCommandRegistry.h"

#include "Core/Commands/Libraries/LCommandTablesLibrary.h"
#include "Core/Logging/Libraries/LLogLibrary.h"

// The log category of failed commands
static constexpr FLogCategory LogCommands = FLogCategory("Commands");

/** The most words of an id, such as the two of "stat fps" */
static constexpr int32 MostIdWords = 3;

TResult<FCommandArguments> FCommandArguments::Parse(TArrayView<const FString> Words, const FCommandDesc& Command)
{
    FCommandArguments Arguments;
    for (const FString& Word : Words)
    {
        if (Word.StartsWith("--"))
        {
            const FStringView Pair = Word.View().Mid(2);
            const int32 Equals = Pair.Find("=");
            if (Equals == 0 || Pair.IsEmpty())
            {
                return MakeError("'{}' has no input name. Use: {}", Word, MCommandRegistry::GetUsage(Command));
            }
            const FString Name(Equals < 0 ? Pair : Pair.Left(Equals));
            if (Arguments.FindArgument(Name) != nullptr)
            {
                return MakeError("{} is given twice. Use: {}", Name, MCommandRegistry::GetUsage(Command));
            }
            FCommandArgument Argument;
            Argument.Name = Name;
            Argument.Value = Equals < 0 ? FString("true") : FString(Pair.Mid(Equals + 1));
            Arguments.Values.Add(MoveTemp(Argument));
            continue;
        }

        // The first words give the input that needs no name
        if (Arguments.Values.IsEmpty())
        {
            const FCommandInput* const Positional = MCommandRegistry::FindPositionalInput(Command);
            if (Positional == nullptr)
            {
                return MakeError("{} takes no input without a name. Use: {}", Command.Id, MCommandRegistry::GetUsage(Command));
            }
            FCommandArgument Argument;
            Argument.Name = Positional->Name;
            Argument.Value = FString(Word);
            Arguments.Values.Add(MoveTemp(Argument));
            continue;
        }
        FString& Value = Arguments.Values.Last().Value;
        Value.Append(Value.IsEmpty() ? FStringView() : FStringView(" "));
        Value.Append(Word);
    }
    return Arguments;
}

FCommandArguments& FCommandArguments::SetArgument(FStringView Name, FStringView Value)
{
    for (FCommandArgument& Argument : Values)
    {
        if (Argument.Name == Name)
        {
            Argument.Value = FString(Value);
            return *this;
        }
    }
    FCommandArgument Argument;
    Argument.Name = FString(Name);
    Argument.Value = FString(Value);
    Values.Add(MoveTemp(Argument));
    return *this;
}

const FString* FCommandArguments::FindArgument(FStringView Name) const
{
    for (const FCommandArgument& Argument : Values)
    {
        if (Argument.Name == Name)
        {
            return &Argument.Value;
        }
    }
    return nullptr;
}

const FString& FCommandArguments::GetArgument(FStringView Name) const
{
    const FString* const Value = FindArgument(Name);
    ENGINE_CHECKF(Value != nullptr, "The command needs --{}. Make it a required input.", Name);
    return *Value;
}

FString FCommandArguments::GetArgumentOr(FStringView Name, FStringView Default) const
{
    const FString* const Value = FindArgument(Name);
    return Value != nullptr ? *Value : FString(Default);
}

TResult<float> FCommandArguments::ReadNumber(FStringView Name, float Default) const
{
    const FString* const Text = FindArgument(Name);
    if (Text == nullptr)
    {
        return Default;
    }
    const TOptional<float> Number = Text->ToFloat();
    if (!Number.IsSet())
    {
        return MakeError("--{} takes a number, not '{}'.", Name, *Text);
    }
    return *Number;
}

bool FCommandArguments::IsOn(FStringView Name) const
{
    const FString* const Value = FindArgument(Name);
    return Value != nullptr && Value->ToBool().Get(false);
}

FString FCommandArguments::ToString() const
{
    FString Text;
    for (const FCommandArgument& Argument : Values)
    {
        Text.Append(Text.IsEmpty() ? FStringView() : FStringView(" "));
        Text.Append(FString::Format("--{}={}", Argument.Name, Argument.Value));
    }
    return Text;
}

void MCommandRegistry::Register(FCommandDesc Command)
{
    // The command kept under the same name hash, if any
    const FName Key = FName::FromRuntime(Command.Id);
    const int32* const Found = Indices.Find(Key.GetTypeHash());
    if (Found == nullptr)
    {
        CheckRegister(Key, nullptr, FStringView());
    }
    else
    {
        const FName FoundKey = FName::FromRuntime(Commands[*Found].Id);
        CheckRegister(Key, &FoundKey, Modules[*Found]);
    }
    ENGINE_CHECKF(static_cast<bool>(Command.Run), "The command '{}' has nothing to run.", Command.Id);
    ENGINE_CHECKF(!Command.bReadsOnly || !Command.bUndoable, "The command '{}' says that it changes nothing, and can be undone.", Command.Id);
    if (Command.bAnswersList)
    {
        for (FCommandInput& Input : LCommandTablesLibrary::GetInputs())
        {
            Command.Inputs.Add(MoveTemp(Input));
        }
    }
    Indices.Add(Key.GetTypeHash(), Commands.Num());
    Commands.Add(MoveTemp(Command));
    Modules.Add(FString(GetRegisteringModule()));
}

bool MCommandRegistry::SetShortcut(FStringView Id, FStringView Shortcut)
{
    const int32 Index = FindIndex(Id);
    if (Index < 0)
    {
        return false;
    }
    Commands[Index].Shortcut = FString(Shortcut);
    return true;
}

void MCommandRegistry::Unregister(FStringView Id)
{
    const int32 Index = FindIndex(Id);
    if (Index < 0)
    {
        return;
    }
    Commands.RemoveAt(Index);
    Modules.RemoveAt(Index);

    // The commands after it moved down by one
    Indices.Remove(FName::FromRuntime(Id).GetTypeHash());
    for (int32 Later = Index; Later < Commands.Num(); ++Later)
    {
        Indices.FindChecked(FName::FromRuntime(Commands[Later].Id).GetTypeHash()) = Later;
    }
}

const FCommandDesc* MCommandRegistry::FindCommand(FStringView Id) const
{
    const int32 Index = FindIndex(Id);
    return Index < 0 ? nullptr : &Commands[Index];
}

const FCommandDesc* MCommandRegistry::FindTyped(TArrayView<const FString> Words, int32& OutCount) const
{
    for (OutCount = LMathLibrary::Min(Words.Num(), MostIdWords); OutCount > 0; --OutCount)
    {
        if (const FCommandDesc* const Command = FindCommand(FString::Join(TArrayView<const FString>(Words.GetData(), OutCount), " ")))
        {
            return Command;
        }
    }
    return nullptr;
}

int32 MCommandRegistry::FindIndex(FStringView Id) const
{
    const int32* const Found = Indices.Find(FName::FromRuntime(Id).GetTypeHash());
    return Found == nullptr ? -1 : *Found;
}

TArray<const FCommandDesc*> MCommandRegistry::GetMenuCommands(FStringView Menu) const
{
    const FString Name(Menu);
    TArray<const FCommandDesc*> Found;
    for (const FCommandDesc& Command : Commands)
    {
        if (Command.Menus.Contains(Name))
        {
            Found.Add(&Command);
        }
    }
    return Found;
}

bool MCommandRegistry::CanRun(FStringView Id) const
{
    const FCommandDesc* const Command = FindCommand(Id);
    return Command != nullptr && (!Command->CanRun || Command->CanRun());
}

TResult<FCommandResult> MCommandRegistry::Run(FStringView Id, const FCommandArguments& Arguments, EChangeSource Source)
{
    const FString Line =
        Arguments.GetValues().IsEmpty() ? FString(Id) : FString::Format("{} {}", Id, Arguments.ToString());
    const FCommandDesc* const Command = FindCommand(Id);
    if (Command == nullptr)
    {
        return CountRun(Line, Source, MakeError("There is no command '{}'.", Id));
    }

    if constexpr (ENGINE_BUILD_SHIPPING)
    {
        if (Command->bCheat)
        {
            return CountRun(Line, Source, MakeError("{} is a cheat, and Shipping builds have no cheats.", Id));
        }
    }

    // The arguments must be inputs of the command, a switch must be on or off, and the required inputs must be there
    for (const FCommandArgument& Argument : Arguments.GetValues())
    {
        const FCommandInput* const Known = Command->Inputs.FindByPredicate([&Argument](const FCommandInput& Input)
        {
            return Input.Name == Argument.Name;
        });
        if (Known == nullptr)
        {
            return CountRun(
                Line, Source, MakeError("{} has no input --{}. Use: {}", Id, Argument.Name, GetUsage(*Command)));
        }
        if (Known->Type == "bool" && !Argument.Value.ToBool().IsSet())
        {
            return CountRun(Line, Source, MakeError("--{} must be true or false, not '{}'. Use: {}", Argument.Name,
                Argument.Value, GetUsage(*Command)));
        }
        if (Known->Type == "number" && !Argument.Value.ToDouble().IsSet())
        {
            return CountRun(Line, Source, MakeError("--{} must be a number, not '{}'. Use: {}", Argument.Name,
                Argument.Value, GetUsage(*Command)));
        }
    }
    for (const FCommandInput& Input : Command->Inputs)
    {
        if (Input.bRequired && Arguments.FindArgument(Input.Name) == nullptr)
        {
            const FString Shown = &Input == FindPositionalInput(*Command) ? FString::Format("<{}>", Input.Name)
                                                                          : FString::Format("--{}", Input.Name);
            return CountRun(Line, Source, MakeError("{} needs {}. Use: {}", Id, Shown, GetUsage(*Command)));
        }
    }
    if (Command->CanRun && !Command->CanRun())
    {
        return CountRun(Line, Source, Command->RunsWhen.IsEmpty() ? MakeError("{} cannot run now.", Command->Title)
                                                                  : MakeError("{} works only {}.", Command->Title, Command->RunsWhen));
    }

    // The function may register or remove commands, so it runs from a copy
    const TFunction<TResult<FCommandResult>(const FCommandArguments&)> Function = Command->Run;
    const bool bAnswersList = Command->bAnswersList;
    const TOptional<EChangeSource> Outer = RunningSource;
    RunningSource = Outer.IsSet() ? Outer : TOptional<EChangeSource>(Source);
    ICommandHistory* const OuterHistory = RunningHistory;
    RunningHistory = Command->bUndoable ? FindHistory(*Command, Arguments) : nullptr;
    if (!Command->bUndoable)
    {
        TResult<FCommandResult> Result = Function(Arguments);
        RunningSource = Outer;
        RunningHistory = OuterHistory;
        if (bAnswersList && Result.IsOk())
        {
            const TResult<void> Cut = LCommandTablesLibrary::Cut(*Result, Arguments);
            return CountRun(Line, Source, Cut.IsOk() ? MoveTemp(Result) : TResult<FCommandResult>(Cut.GetError()));
        }
        return CountRun(Line, Source, MoveTemp(Result));
    }
    ICommandHistory* const Changed = RunningHistory;
    ENGINE_CHECKF(Changed != nullptr, "The undoable command '{}' runs with no history. Give the commands one with SetHistory.", Id);

    // A command that another one runs is a change by whoever ran the outer one
    Changed->Begin(Command->Title, RunningSource.GetValue());
    TResult<FCommandResult> Result = Function(Arguments);
    RunningSource = Outer;
    RunningHistory = OuterHistory;
    ENGINE_CHECKF(Result.IsError() || !Result->Later, "The undoable command '{}' answers later, when its undo step is over.", Id);
    if (Result.IsOk())
    {
        Changed->AddCommand(Line);
    }
    Changed->End();
    return CountRun(Line, Source, MoveTemp(Result));
}

ICommandHistory* MCommandRegistry::FindHistory(const FCommandDesc& Command, const FCommandArguments& Arguments) const
{
    const FString* const Changed = Command.ChangesInput.IsEmpty() ? nullptr : Arguments.FindArgument(Command.ChangesInput);
    ICommandHistory* const Own = Changed != nullptr && HistoryFinder ? HistoryFinder(*Changed) : nullptr;
    return Own != nullptr ? Own : History;
}

TResult<FCommandResult> MCommandRegistry::CountRun(FStringView Line, EChangeSource Source, TResult<FCommandResult> Result)
{
    // The console and tools print their own errors; panel failures warn in the log
    ++RunCount;
    if (!Result.IsOk() && Source == EChangeSource::Editor)
    {
        LLogLibrary::Warning(LogCommands, "{}: {}", Line, Result.GetError().Message);
    }
    return Result;
}

TResult<FCommandResult> MCommandRegistry::RunLine(FStringView Line, EChangeSource Source)
{
    const TArray<FString> Words = FString(Line).Split(" ", true);
    if (Words.IsEmpty())
    {
        return CountRun(Line, Source, MakeError("The line has no command."));
    }
    int32 Count = 0;
    const FCommandDesc* const Command = FindTyped(Words, Count);
    if (Command == nullptr)
    {
        return CountRun(Line, Source, MakeError("There is no command '{}'. 'help' lists them.", Words[0]));
    }
    const TResult<FCommandArguments> Arguments =
        FCommandArguments::Parse(TArrayView<const FString>(Words.GetData() + Count, Words.Num() - Count), *Command);
    if (Arguments.IsError())
    {
        return CountRun(Line, Source, TResult<FCommandResult>(Arguments.GetError()));
    }
    return Run(FString(Command->Id), *Arguments, Source);
}

const FCommandInput* MCommandRegistry::FindPositionalInput(const FCommandDesc& Command)
{
    for (const FCommandInput& Input : Command.Inputs)
    {
        if (Input.bRequired)
        {
            return &Input;
        }
    }

    // Without a required input, the first one, unless it is a switch
    return Command.Inputs.IsEmpty() || Command.Inputs[0].Type == "bool" ? nullptr : &Command.Inputs[0];
}

FString MCommandRegistry::GetUsage(const FCommandDesc& Command)
{
    // The input without a name must be typed first, so the usage shows it first
    const FCommandInput* const Positional = FindPositionalInput(Command);
    FString Usage(Command.Id);
    if (Positional != nullptr)
    {
        Usage.Append(Positional->bRequired ? FString::Format(" <{}>", Positional->Name)
                                           : FString::Format(" [<{}>]", Positional->Name));
    }
    for (const FCommandInput& Input : Command.Inputs)
    {
        if (&Input != Positional)
        {
            Usage.Append(Input.bRequired ? FString::Format(" --{}=<{}>", Input.Name, Input.Type)
                                         : FString::Format(" [--{}=<{}>]", Input.Name, Input.Type));
        }
    }
    return Usage;
}
