#include "Editor/PlayChanges/Libraries/LPlayChangesLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/PlayChanges/Tools/MPlayChangesTool.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "UI/Objects/MUIContext.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"

void LPlayChangesLibrary::RegisterCommands(MEditorTool& Tool, MEditor& Editor)
{
    FCommandDesc Command("play.keep", "Keep Changes Made While Playing");
    Command.Category = "Play";
    Command.Description = "Copies your hand changes into the scene as one undo step.";
    Command.RunsWhen = "after you changed something in a game that plays, once it is stopped";
    Command.CanRun = [&Editor]()
    {
        return Editor.CanEdit() && !GetDifferent(Editor).IsEmpty();
    };
    Command.Run = [&Editor](const FCommandArguments&)
    {
        return Keep(Editor);
    };
    Tool.RegisterCommand(MoveTemp(Command));
}

void LPlayChangesLibrary::Update(MEditor& Editor)
{
    FPlayChangesData& Data = GetData(Editor);
    const bool bPlaying = Editor.IsPlaying();
    if (bPlaying == Data.bWasPlaying)
    {
        return;
    }
    Data.bWasPlaying = bPlaying;
    if (bPlaying)
    {
        Data.Changes.SetNum(0);
        Data.Places.Clear();
        Data.File = Editor.GetActiveFile().GetSceneFile();
        return;
    }
    Offer(Editor);
}

void LPlayChangesLibrary::Note(MEditor& Editor, FEntity Entity, FStringView Path)
{
    if (!Editor.IsPlaying() || !Entity.IsValid() || !Entity.GetId().IsValid())
    {
        return;
    }
    const TResult<FPropertyTarget> Target = LEntityPropertiesLibrary::Find(Editor.GetApplication().GetComponentTypes(), Entity, Path);
    if (Target.IsError() || Target->Property->Type == EPropertyType::Struct)
    {
        return;
    }
    FPlayChangesData& Data = GetData(Editor);
    TArray<int32>& Places = Data.Places.FindOrAdd(Entity.GetId());
    for (const int32 Place : Places)
    {
        // A list or a type that changed before keeps what changes inside it now, whose path the scene may not have
        FPlayChange& Known = Data.Changes[Place];
        if (!Path.StartsWith(FString::Format("{}.", Known.Path)) && !Path.StartsWith(FString::Format("{}[", Known.Path)))
        {
            continue;
        }
        const TResult<FPropertyTarget> Whole =
            LEntityPropertiesLibrary::Find(Editor.GetApplication().GetComponentTypes(), Entity, Known.Path);
        if (Whole.IsOk())
        {
            Known.Value = LPropertyTextLibrary::WriteValue(*Whole->Property, Whole->Property->GetAddress(Whole->Object));
            return;
        }
    }
    FPlayChange Change;
    Change.Entity = Entity.GetId();
    Change.Path = FString(Path);
    Change.Value = LPropertyTextLibrary::WriteValue(*Target->Property, Target->Property->GetAddress(Target->Object));
    for (const int32 Place : Places)
    {
        if (Data.Changes[Place].Path == Change.Path)
        {
            Data.Changes[Place] = MoveTemp(Change);
            return;
        }
    }
    Places.Add(Data.Changes.Num());
    Data.Changes.Add(MoveTemp(Change));
}

TArray<FPlayChange> LPlayChangesLibrary::GetDifferent(MEditor& Editor)
{
    const FPlayChangesData& Data = GetData(Editor);
    TArray<FPlayChange> Different;
    if (Data.Changes.IsEmpty() || Editor.GetActiveFile().GetSceneFile() != Data.File)
    {
        return Different;
    }
    MWorld& World = Editor.GetTransactions().GetWorld();
    for (const FPlayChange& Change : Data.Changes)
    {
        const FEntity Entity = World.FindById(Change.Entity);
        if (!Entity.IsValid())
        {
            continue;
        }
        const TResult<FPropertyTarget> Target =
            LEntityPropertiesLibrary::Find(Editor.GetApplication().GetComponentTypes(), Entity, Change.Path);
        if (Target.IsOk()
            && LPropertyTextLibrary::WriteValue(*Target->Property, Target->Property->GetAddress(Target->Object)) != Change.Value)
        {
            Different.Add(Change);
        }
    }
    return Different;
}

TResult<FCommandResult> LPlayChangesLibrary::Keep(MEditor& Editor)
{
    const TArray<FPlayChange> Changes = GetDifferent(Editor);
    MTransactions& Transactions = Editor.GetTransactions();
    TArray<FEntity> Entities;
    for (const FPlayChange& Change : Changes)
    {
        Entities.Add(Transactions.GetWorld().FindById(Change.Entity));
    }
    const TArray<FString> References = LWorldCommandsLibrary::GetReferences(Entities);
    int32 Kept = 0;
    TOptional<FError> Failed;
    Transactions.Begin("Keep Changes Made While Playing", EChangeSource::Editor);
    for (int32 Index = 0; Index < Changes.Num(); ++Index)
    {
        const FPlayChange& Change = Changes[Index];
        const TResult<FCommandResult> Set = Editor.GetCommands().Run("property.set",
            FCommandArguments()
                .SetArgument("entity", References[Index])
                .SetArgument("path", Change.Path)
                .SetArgument("value", Change.Value),
            EChangeSource::Editor);
        if (Set.IsOk())
        {
            ++Kept;
        }
        else
        {
            Failed = Set.GetError();
        }
    }
    Transactions.End();
    if (Failed.IsSet())
    {
        return MakeError("Kept {} of {} values: {}", Kept, Changes.Num(), Failed->Message);
    }
    return FCommandResult(FString::Format("Kept {} from the game.", FString::FormatCount(Kept, "value", "values")));
}

void LPlayChangesLibrary::Offer(MEditor& Editor)
{
    const TArray<FPlayChange> Changes = GetDifferent(Editor);
    if (Changes.IsEmpty())
    {
        return;
    }
    const FEntity First = Editor.GetTransactions().GetWorld().FindById(Changes[0].Entity);
    const FString Text = Changes.Num() == 1
        ? FString::Format("You changed {} of '{}' while playing.", Changes[0].Path.Split(".").Last(), First.GetName())
        : FString::Format("You changed {} values while playing.", Changes.Num());
    FUINotifyAction Action;
    Action.Label = "Keep";
    Action.Run = [&Editor]()
    {
        (void)Editor.RunCommand("play.keep");
    };
    Editor.GetApplication().GetUI().Notify(EUINotify::Info, Text, MoveTemp(Action));
}

FPlayChangesData& LPlayChangesLibrary::GetData(const MEditor& Editor)
{
    return Editor.GetTool<MPlayChangesTool>().Data;
}
