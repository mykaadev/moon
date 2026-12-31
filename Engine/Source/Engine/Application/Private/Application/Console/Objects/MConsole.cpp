#include "Application/Console/Objects/MConsole.h"

#include "Core/Commands/Libraries/LCommandTablesLibrary.h"

static constexpr FLogCategory LogConsole = FLogCategory("Console");

MConsole::MConsole(MSettingRegistry& InSettings, MCommandRegistry& InCommands)
    : Settings(InSettings), Commands(InCommands)
{
    RegisterOwnCommands();
}

void MConsole::Execute(FStringView Line)
{
    const FString Text = FString(Line.TrimStartAndEnd());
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
    Print(FString::Format("\xE2\x80\xBA {}", Text), EConsoleTone::Input);

    // A failed command prints as an error, which also fails its line in a command file
    const TResult<FCommandResult> Result = Run(Text);
    if (Result.IsError())
    {
        Print(Result.GetError().Message, EConsoleTone::Error);
        return;
    }
    Follow(*Result);
    if (const FString Answer = LCommandTablesLibrary::GetText(*Result); !Answer.IsEmpty())
    {
        Print(Answer);
    }
}

TResult<FCommandResult> MConsole::Run(FStringView Line)
{
    const FString Text = FString(Line.TrimStartAndEnd());
    if (Text.IsEmpty())
    {
        return MakeError("There is no line to run.");
    }

    // A setting: its name shows it, its name and a value changes it for the session
    const FString Name = Text.Split(" ", true)[0];
    if (const TOptional<FSettingInfo> Setting = Settings.FindSetting(Name))
    {
        return RunSetting(*Setting, Text.View().RightChop(Name.Len()).TrimStartAndEnd());
    }
    return Commands.RunLine(Text, EChangeSource::Console);
}

TResult<FCommandResult> MConsole::RunSetting(const FSettingInfo& Info, FStringView Value)
{
    if (!Value.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(Settings.SetValue(Info.Name, Value, ESettingLayer::Console));
        return FCommandResult(FString::Format("{} = {}", Info.Name, Settings.FindSetting(Info.Name)->Value));
    }
    FString Notes = FString::Format("default {}, from the {} layer", Info.DefaultValue, MSettingRegistry::GetLayerName(Info.Source));
    Notes += Info.bReadOnly ? FStringView(", read at start") : FStringView();
    Notes += Info.bCheat ? FStringView(", cheat") : FStringView();
    const FString Line = FString::Format("{} = {}   ({})", Info.Name, Info.Value, Notes);
    return FCommandResult(Info.Description.IsEmpty() ? Line : FString::Format("{}\n{}", Line, Info.Description));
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

void MConsole::RegisterOwnCommands()
{
    FCommandDesc Help("help", "List Commands");
    Help.Category = "Console";
    Help.Description = "Lists the names of the commands.";
    Help.bReadsOnly = true;
    Help.Run = [this](const FCommandArguments&) { return ListCommands(); };
    Commands.Register(MoveTemp(Help));

    FCommandDesc List("cvars", "List Settings");
    List.Category = "Console";
    List.Description = "Lists the settings with their values.";
    List.Inputs = {FCommandInput::MakeOptional("prefix", "text", "Only the settings whose names start with this, such as r.")};
    List.bReadsOnly = true;
    List.Run = [this](const FCommandArguments& Arguments) { return ListSettings(Arguments.GetArgumentOr("prefix", "")); };
    Commands.Register(MoveTemp(List));

    FCommandDesc Reset("reset", "Reset Setting");
    Reset.Category = "Console";
    Reset.Description = "Undoes the console's change to a setting.";
    Reset.Inputs = {FCommandInput::MakeRequired("setting", "text", "The name of the setting, such as r.VSync")};
    Reset.Run = [this](const FCommandArguments& Arguments) { return ResetSetting(Arguments.GetArgument("setting")); };
    Commands.Register(MoveTemp(Reset));

    FCommandDesc ClearLines("clear", "Clear Console");
    ClearLines.Category = "Console";
    ClearLines.Description = "Removes the console's output.";
    ClearLines.Run = [this](const FCommandArguments&)
    {
        Clear();
        return FCommandResult();
    };
    Commands.Register(MoveTemp(ClearLines));
}

TResult<FCommandResult> MConsole::ListCommands() const
{
    TArray<FString> Names;
    for (const FCommandDesc& Command : Commands.GetCommands())
    {
        Names.Add(Command.Id);
    }
    Names.Sort();
    return FCommandResult(FString::Format("Commands: {}.\nSettings: type a name to read one, or a name and a value to set it. Try cvars r.", FString::Join(Names, ", ")));
}

TResult<FCommandResult> MConsole::ListSettings(FStringView Prefix) const
{
    FCommandTable Table;
    Table.Columns = {"Setting", "Value", "What it does"};
    for (const FSettingInfo& Setting : Settings.GetSettings())
    {
        if (Setting.Name.StartsWith(Prefix, ECaseSensitivity::Insensitive))
        {
            Table.Rows.Add({Setting.Name, Setting.Value, Setting.Description});
        }
    }
    if (Table.Rows.IsEmpty())
    {
        return MakeError("No setting starts with '{}'.", Prefix);
    }
    Table.Total = Table.Rows.Num();
    FCommandResult Result;
    Result.Table = MoveTemp(Table);
    return Result;
}

TResult<FCommandResult> MConsole::ResetSetting(FStringView Name)
{
    if (!Settings.FindSetting(Name).IsSet())
    {
        return MakeError("There is no setting '{}'.", Name);
    }
    Settings.ResetValue(Name, ESettingLayer::Console);
    const FSettingInfo After = *Settings.FindSetting(Name);
    return FCommandResult(FString::Format("{} = {}, from the {} layer", After.Name, After.Value, MSettingRegistry::GetLayerName(After.Source)));
}
