#include "PlayChanges/Library/FPlayChanges.h"

#include "Application/MApplication.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "MEditor.h"
#include "Menus/UI/SMenuList.h"
#include "PlayChanges/MPlayChangesTool.h"
#include "Reflection/Library/FPropertyText.h"
#include "SceneEditing/MSceneDocument.h"
#include "Transactions/MTransactions.h"
#include "UI/MUIContext.h"

void FPlayChanges::RegisterCommands(MEditorTool& Tool, MEditor& Editor)
{
    FCommandDesc Command("play.keep", "Keep Changes Made While Playing");
    Command.Category = "Play";
    Command.Description = "Copies your hand changes into the scene as one undo step.";
    Command.CanRun = [&Editor]()
    {
        return Editor.CanEdit() && !GetDifferent(Editor).IsEmpty();
    };
    Command.Run = [&Editor](const MCommandArguments&)
    {
        return Keep(Editor);
    };
    Tool.RegisterCommand(MoveTemp(Command));
}

void FPlayChanges::Update(MEditor& Editor)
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
        Data.File = Editor.GetActiveFile().GetSceneFile();
        return;
    }
    Offer(Editor);
}

void FPlayChanges::Note(MEditor& Editor, MEntity Entity, FStringView Path)
{
    if (!Editor.IsPlaying() || !Entity.IsValid() || !Entity.GetId().IsValid())
    {
        return;
    }
    const TResult<FPropertyTarget> Target = FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Entity, Path);
    if (Target.IsError() || Target->Property->Type == EPropertyType::Struct)
    {
        return;
    }
    FPlayChangesData& Data = GetData(Editor);
    for (FPlayChange& Known : Data.Changes)
    {
        // A list or a type that changed before keeps what changes inside it now, whose path the scene may not have
        const bool bInside = Known.Entity == Entity.GetId()
            && (Path.StartsWith(FString::Format("{}.", Known.Path)) || Path.StartsWith(FString::Format("{}[", Known.Path)));
        const TResult<FPropertyTarget> Whole = bInside
            ? FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Entity, Known.Path)
            : TResult<FPropertyTarget>(MakeError("It is another value."));
        if (Whole.IsOk())
        {
            Known.Value = FPropertyText::WriteValue(*Whole->Property, Whole->Property->GetAddress(Whole->Object));
            return;
        }
    }
    FPlayChange Change;
    Change.Entity = Entity.GetId();
    Change.Path = FString(Path);
    Change.Value = FPropertyText::WriteValue(*Target->Property, Target->Property->GetAddress(Target->Object));
    const int32 Known = Data.Changes.IndexOfByPredicate([&Change](const FPlayChange& Other)
    {
        return Other.Entity == Change.Entity && Other.Path == Change.Path;
    });
    if (Known != IndexNone)
    {
        Data.Changes[Known] = MoveTemp(Change);
        return;
    }
    Data.Changes.Add(MoveTemp(Change));
}

TArray<FPlayChange> FPlayChanges::GetDifferent(MEditor& Editor)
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
        const MEntity Entity = World.FindById(Change.Entity);
        if (!Entity.IsValid())
        {
            continue;
        }
        const TResult<FPropertyTarget> Target =
            FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Entity, Change.Path);
        if (Target.IsOk()
            && FPropertyText::WriteValue(*Target->Property, Target->Property->GetAddress(Target->Object)) != Change.Value)
        {
            Different.Add(Change);
        }
    }
    return Different;
}

TResult<FCommandResult> FPlayChanges::Keep(MEditor& Editor)
{
    const TArray<FPlayChange> Changes = GetDifferent(Editor);
    MTransactions& Transactions = Editor.GetTransactions();
    int32 Kept = 0;
    TOptional<FError> Failed;
    Transactions.Begin("Keep Changes Made While Playing", EChangeSource::Editor);
    for (const FPlayChange& Change : Changes)
    {
        const MEntity Entity = Transactions.GetWorld().FindById(Change.Entity);
        const TResult<FCommandResult> Set = Editor.GetCommands().Run("property.set",
            MCommandArguments()
                .SetArgument("entity", FWorldCommands::GetReference(Entity))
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

void FPlayChanges::Offer(MEditor& Editor)
{
    const TArray<FPlayChange> Changes = GetDifferent(Editor);
    if (Changes.IsEmpty())
    {
        return;
    }
    const MEntity First = Editor.GetTransactions().GetWorld().FindById(Changes[0].Entity);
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

FPlayChangesData& FPlayChanges::GetData(const MEditor& Editor)
{
    return Editor.GetTool<MPlayChangesTool>().Data;
}
