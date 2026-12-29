#include "Application/CommandBar/Types/FCommandBarLines.h"

#include "Application/CommandBar/Types/FCommandBarSearch.h"
#include "Application/Console/Objects/MConsole.h"
#include "Application/Objects/MApplication.h"
#include "Core/Commands/Libraries/LCommandTablesLibrary.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "UI/Libraries/LUILibrary.h"

/** The log category of the lists that commands answer with */
static constexpr FLogCategory LogCommandBar = FLogCategory("CommandBar");

FCommandBarLines::FCommandBarLines(MApplication& InApplication)
    : Application(InApplication), Commands(InApplication.GetRegistries().GetRegistry<MCommandRegistry>())
{
}

void FCommandBarLines::Find(FCommandBarSearch& Search)
{
    if (Search.Wants(">"))
    {
        AddCommands(Search);
        AddSettings(Search);
    }
}

void FCommandBarLines::FindEmpty(FCommandBarSearch& Search)
{
    // The lines that ran last, to run again
    const FColor Color = LUILibrary::GetStyle().Colors.TextMuted;
    for (int32 Index = 0; Index < Search.GetData().Lines.Num(); ++Index)
    {
        FCommandBarItem Item;
        Item.Kind = FCommandBarKinds::Line;
        Item.Id = Search.GetData().Lines[Index];
        Item.Name = Item.Id;
        Item.Head = Index == 0 ? FString("Ran Lately") : FString();
        Item.Icon = EUIIcon::Terminal;
        Item.IconColor = Color;
        Search.Add(MoveTemp(Item));
    }
}

void FCommandBarLines::AddCommands(FCommandBarSearch& Search)
{
    const FColor Color = LUILibrary::GetStyle().Colors.TextMuted;
    for (const FCommandDesc& Command : Commands.GetCommands())
    {
        FCommandBarItem Item;
        Item.Kind = FCommandBarKinds::Command;
        Item.Id = Command.Id;
        Item.Name = Command.Title;
        Item.Context = Command.Category;
        Item.Key = Command.Shortcut;
        Item.Tip = Command.Description;
        Item.Icon = EUIIcon::Terminal;
        Item.IconColor = Color;
        if (!Commands.CanRun(Command.Id))
        {
            Item.Reason = Command.RunsWhen.IsEmpty() ? FString("Not available now.") : FString::Format("Works only {}.", Command.RunsWhen);
        }
        const bool bById = !Search.GetText().IsEmpty() && Command.Id.Contains(Search.GetText(), ECaseSensitivity::Insensitive);
        Search.Add(MoveTemp(Item), Search.GetData().Ran.Contains(Command.Id) ? -2 : 0, bById);
    }
}

void FCommandBarLines::AddSettings(FCommandBarSearch& Search)
{
    if (!bSettingRows || !Search.GetSign().IsEmpty())
    {
        return;
    }

    // One waits for its value
    const FColor Color = LUILibrary::GetStyle().Colors.TextMuted;
    for (const FSettingInfo& Info : Application.GetSubsystem<MSettingRegistry>().GetSettings())
    {
        FCommandBarItem Item;
        Item.Kind = FCommandBarKinds::Text;
        Item.Id = FString::Format("{} ", Info.Name);
        Item.Name = Info.Name;
        Item.Context = FString::Format("= {}", Info.Value);
        Item.Tip = Info.Description;
        Item.Icon = EUIIcon::Settings;
        Item.IconColor = Color;
        Search.Add(MoveTemp(Item), 2);
    }
}

void FCommandBarLines::FindFirst(FCommandBarSearch& Search)
{
    if (Search.IsEmpty() || !Search.Wants(">"))
    {
        return;
    }
    const FString Typed(Search.GetData().Query.View().RightChop(Search.GetSign().Len()).TrimStartAndEnd());
    const TArray<FString> Words = Typed.Split(" ", true);
    int32 Count = 0;
    FCommandBarItem Item;
    Item.Kind = FCommandBarKinds::Line;
    Item.Id = Typed;
    Item.Name = Typed;
    Item.Key = "Enter";
    Item.Icon = EUIIcon::Terminal;
    Item.IconColor = LUILibrary::GetStyle().Colors.Accent;
    if (const FCommandDesc* const Command = Commands.FindTyped(Words, Count))
    {
        Item.Context = FString(MCommandRegistry::GetUsage(*Command).View().Mid(Command->Id.Len()).TrimStartAndEnd());
        Item.Tip = Command->Description;
        Search.Insert(MoveTemp(Item), 0);
        return;
    }

    if (Application.GetSubsystem<MSettingRegistry>().FindSetting(Words[0]).IsSet())
    {
        Item.Context = "Setting";
        Search.Insert(MoveTemp(Item), 0);
    }
}

TOptional<TResult<FString>> FCommandBarLines::Run(const FCommandBarItem& Item)
{
    if (Item.Kind == FCommandBarKinds::Command)
    {
        const TResult<FCommandResult> Result = Commands.Run(Item.Id, {}, EChangeSource::Editor);
        if (Result.IsOk())
        {
            Application.GetConsole().Follow(*Result);
        }
        return Result.IsOk() ? TResult<FString>(ShowAnswer(*Result)) : TResult<FString>(MakeError("{}", Result.GetError().Message));
    }
    if (Item.Kind == FCommandBarKinds::Line)
    {
        return RunLine(Item.Id);
    }
    return {};
}

TResult<FString> FCommandBarLines::RunLine(const FString& Line)
{
    int32 Count = 0;
    const TArray<FString> Words = Line.Split(" ", true);
    MConsole& Console = Application.GetConsole();
    const TResult<FCommandResult> Result =
        Commands.FindTyped(Words, Count) != nullptr ? Commands.RunLine(Line, EChangeSource::Editor) : Console.Run(Line);
    ENGINE_RETURN_IF_ERROR(Result);
    Console.Follow(*Result);
    return ShowAnswer(*Result);
}

FString FCommandBarLines::ShowAnswer(const FCommandResult& Result)
{
    if (!Result.Table.IsSet() || Result.Table->Rows.IsEmpty())
    {
        return Result.Message;
    }

    // A list is too long for the small answer below the bar, which also goes away
    for (const FString& Line : LCommandTablesLibrary::GetText(Result).Split("\n", true))
    {
        LLogLibrary::Info(LogCommandBar, "{}", Line);
    }
    return FString::Format("{} The list is in the Output Log.", Result.Message).TrimStartAndEnd();
}

FString FCommandBarLines::GetScope(FStringView Sign) const
{
    return FString(Sign == ">" ? FStringView("Commands") : FStringView());
}

FString FCommandBarLines::GetLineToFill(const FCommandDesc& Command)
{
    for (const FCommandInput& Input : Command.Inputs)
    {
        if (Input.bRequired)
        {
            return FString::Format("{} --{}=", Command.Id, Input.Name);
        }
    }
    return FString();
}
