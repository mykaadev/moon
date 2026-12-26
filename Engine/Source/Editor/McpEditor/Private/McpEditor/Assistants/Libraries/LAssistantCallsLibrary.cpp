#include "McpEditor/Assistants/Libraries/LAssistantCallsLibrary.h"

#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Json/Libraries/LJsonWriterLibrary.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"

FString LAssistantCallsLibrary::GetReply(const FAssistantCall& Call)
{
    TArray<FJsonField> Fields = {FJsonField("ok", LJsonWriterLibrary::Bool(Call.bWorked)), FJsonField("text", LJsonWriterLibrary::String(Call.Answer))};
    if (!Call.Pictures.IsEmpty())
    {
        TArray<FString> Pictures;
        for (const FString& Picture : Call.Pictures)
        {
            Pictures.Add(LJsonWriterLibrary::String(Picture));
        }
        Fields.Add(FJsonField("pictures", LJsonWriterLibrary::Array(Pictures)));
    }
    return LJsonWriterLibrary::Object(Fields);
}

TResult<FString> LAssistantCallsLibrary::FindCommands(const MCommandRegistry& Commands, const FJsonValue& Inputs)
{
    if (const FString Id = Inputs.FindText("id"); !Id.IsEmpty())
    {
        const FCommandDesc* const Command = Commands.FindCommand(Id);
        return Command != nullptr ? TResult<FString>(Describe(*Command)) : MakeError("There is no command '{}'. Search for a word of it.", Id);
    }
    const FString Search = Inputs.FindText("search");
    TArray<FString> Lines;
    int32 Found = 0;
    if (Search.IsEmpty())
    {
        TMap<FString, int32> Groups;
        TArray<FString> Names;
        for (const FCommandDesc& Command : Commands.GetCommands())
        {
            ++Groups.FindOrAdd(Command.Category);
            Names.AddUnique(Command.Category);
        }
        Names.Sort();
        for (const FString& Name : Names)
        {
            Lines.Add(FString::Format("{}: {}", Name, FString::FormatCount(*Groups.Find(Name), "command", "commands")));
        }
        return FString::Format("The groups of commands. Search for a group or for other words.\n{}", FString::Join(Lines, "\n"));
    }
    for (const FCommandDesc& Command : Commands.GetCommands())
    {
        if (!LTextSearchLibrary::Matches(Search, {Command.Id, Command.Title, Command.Category, Command.Description}))
        {
            continue;
        }
        if (++Found <= MaxFound)
        {
            Lines.Add(FString::Format("{}{}: {}", MCommandRegistry::GetUsage(Command), Command.bReadsOnly ? "" : " (changes)", Command.Description));
        }
    }
    if (Found == 0)
    {
        return MakeError("No command has '{}'. Search for what a command does, such as create, rename or play, or leave the search out for the groups of commands. The commands of the project's own console are found with the command console.find.", Search);
    }
    if (Found > MaxFound)
    {
        Lines.Add(FString::Format("{} more. Search for more words.", Found - MaxFound));
    }
    return FString::Join(Lines, "\n");
}

FString LAssistantCallsLibrary::Describe(const FCommandDesc& Command)
{
    TArray<FString> Lines = {FString::Format("{} ({})", Command.Id, Command.Title), Command.Description,
        FString(Command.bReadsOnly       ? "It only reads."
                    : Command.bUndoable ? "It edits the open scene or prefab, so run it with the tool change. The command edit.undo takes it back."
                                        : "It changes or shows something, so run it with the tool change. It is not in the undo history of the scene.")};
    if (!Command.RunsWhen.IsEmpty())
    {
        Lines.Add(FString::Format("It works only {}.", Command.RunsWhen));
    }
    Lines.Add(Command.Inputs.IsEmpty() ? FString("It has no inputs.") : FString("Inputs:"));
    for (const FCommandInput& Input : Command.Inputs)
    {
        Lines.Add(FString::Format("- {} ({}{}): {}", Input.Name, Input.Type, Input.bRequired ? ", required" : "", Input.Description));
    }
    return FString::Join(Lines, "\n");
}

TResult<FCommandArguments> LAssistantCallsLibrary::ReadInputs(const FCommandDesc& Command, const FJsonValue& Item)
{
    FCommandArguments Inputs;
    const FJsonValue* const Given = Item.Find("inputs");
    if (Given != nullptr && Given->Type != EJsonType::Object && Given->Type != EJsonType::Null)
    {
        return MakeError("its inputs are an object, such as {{\"search\":\"Lamp\"}}.");
    }
    for (int32 Index = 0; Given != nullptr && Index < Given->Keys.Num(); ++Index)
    {
        // Lists such as [0, 120, 0] are written the same in JSON and in a command
        const FJsonValue& Value = Given->Items[Index];
        if (Value.Type != EJsonType::Null)
        {
            Inputs.SetArgument(Given->Keys[Index], Value.Type == EJsonType::String ? Value.Text : Value.ToText());
        }
    }
    if (Command.bAnswersList && Inputs.FindArgument("count") == nullptr)
    {
        Inputs.SetArgument("count", DefaultCount);
    }
    return Inputs;
}

FString LAssistantCallsLibrary::GetText(const FCommandResult& Result)
{
    if (!Result.Table.IsSet() || Result.Table->Rows.IsEmpty())
    {
        return Result.Message;
    }

    // The names of the columns stand there once, which costs an AI program less than names in each row
    TArray<FString> Lines;
    if (!Result.Message.IsEmpty())
    {
        Lines.Add(Result.Message);
    }
    Lines.Add(FString::Join(Result.Table->Columns, "\t"));
    for (const TArray<FString>& Row : Result.Table->Rows)
    {
        Lines.Add(FString::Join(Row, "\t").Replace("\n", " "));
    }
    return FString::Join(Lines, "\n");
}
