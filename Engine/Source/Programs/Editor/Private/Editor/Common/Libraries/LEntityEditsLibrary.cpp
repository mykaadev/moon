#include "Editor/Common/Libraries/LEntityEditsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/PlayChanges/Tools/MPlayChangesTool.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"

void LEntityEditsLibrary::Record(TOptional<FEntityEdit>& Edit, MEditor& Editor, FEntity Entity, const TArray<FEntity>& Others, FStringView Title,
    FEntityChange Change)
{
    // A panel writes the values itself, so the world hears of the change here, in play too
    Entity.MarkChanged();
    for (const FEntity Other : Others)
    {
        Other.MarkChanged();
    }
    if (Edit.IsSet() && Edit->Entity != Entity)
    {
        End(Edit, Editor);
    }
    if (!Edit.IsSet())
    {
        Edit = Begin(Editor, Entity, Others, Title);
    }

    // A drag changes one property in every frame, and the end of it writes one line for them all
    Edit->Changes.AddUnique(Change);
}

void LEntityEditsLibrary::Cancel(TOptional<FEntityEdit>& Edit, MEditor& Editor)
{
    if (Edit.IsSet())
    {
        Edit.Reset();
        (void)Editor.GetTransactions().Cancel();
    }
}

void LEntityEditsLibrary::End(TOptional<FEntityEdit>& Edit, MEditor& Editor)
{
    if (!Edit.IsSet())
    {
        return;
    }
    const FEntityEdit Ended = MoveTemp(Edit.GetValue());
    Edit.Reset();
    if (Ended.bPlaying)
    {
        NotePlay(Editor, Ended);
        return;
    }
    MTransactions& Transactions = Editor.GetTransactions();
    if (!Transactions.IsOpen())
    {
        return;
    }
    if (Ended.Entity.IsValid())
    {
        for (const FString& Line : GetChangeCommands(Editor, Ended))
        {
            Transactions.AddCommand(Line);
        }
    }
    Transactions.End();
}

void LEntityEditsLibrary::EndFrame(TOptional<FEntityEdit>& Edit, MEditor& Editor, bool bFieldHeld)
{
    if (!Edit.IsSet())
    {
        return;
    }

    // In play each frame's changes count at once, as the game itself may change the values in the next one
    if (Edit->bPlaying)
    {
        End(Edit, Editor);
        return;
    }
    if (bFieldHeld)
    {
        return;
    }

    // Esc lets go of the field and takes the edit back, for every entity it changed
    if (LUILibrary::IsShortcutPressed("Esc", true))
    {
        Cancel(Edit, Editor);
    }
    else
    {
        End(Edit, Editor);
    }
}

void LEntityEditsLibrary::SetActive(MEditor& Editor, FEntity Entity, bool bActive)
{
    if (Editor.IsPlaying())
    {
        Entity.SetActive(bActive);
        return;
    }
    (void)Editor.RunCommand("entity.setActive",
        FCommandArguments()
            .SetArgument("entity", LWorldCommandsLibrary::GetReference(Entity))
            .SetArgument("active", bActive ? "true" : "false"));
}

FEntityEdit LEntityEditsLibrary::Begin(MEditor& Editor, FEntity Entity, const TArray<FEntity>& Others, FStringView Title)
{
    FEntityEdit Edit;
    Edit.Entity = Entity;
    Edit.Others = Others;
    Edit.bPlaying = Editor.IsPlaying();
    if (Edit.bPlaying)
    {
        return Edit;
    }
    Edit.Reference = LWorldCommandsLibrary::GetReference(Entity);
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(Title, EChangeSource::Editor);
    Transactions.Modify(Entity);
    for (const FEntity Other : Others)
    {
        Transactions.Modify(Other);
    }
    return Edit;
}

void LEntityEditsLibrary::NotePlay(MEditor& Editor, const FEntityEdit& Ended)
{
    for (const FEntityChange& Change : Ended.Changes)
    {
        Editor.GetTool<MPlayChangesTool>().Note(Ended.Entity, Change.Path);
        for (const FEntity Other : Ended.Others)
        {
            Editor.GetTool<MPlayChangesTool>().Note(Other, Change.Path);
        }
    }
}

TArray<FString> LEntityEditsLibrary::GetChangeCommands(MEditor& Editor, const FEntityEdit& Ended)
{
    TArray<FString> Lines;
    TArray<FEntity> Edited = {Ended.Entity};
    Edited.Append(Ended.Others);
    TArray<FString> References = {Ended.Reference};
    References.Append(LWorldCommandsLibrary::GetReferences(Ended.Others));
    for (int32 Index = 0; Index < Edited.Num(); ++Index)
    {
        const FEntity Target = Edited[Index];
        const FString& Reference = References[Index];
        if (!Target.IsValid())
        {
            continue;
        }
        for (const FEntityChange& Change : Ended.Changes)
        {
            const TResult<FPropertyTarget> Property =
                LEntityPropertiesLibrary::Find(Editor.GetApplication().GetComponentTypes(), Target, Change.Path);
            if (Property.IsError() || Property->Property->Type == EPropertyType::Struct)
            {
                continue;
            }
            Lines.Add(Change.bReset
                ? FString::Format("{} --entity={} --path={}", Change.bFromPrefab ? "prefab.revert" : "property.reset",
                      Reference, Change.Path)
                : FString::Format("property.set --entity={} --path={} --value={}", Reference, Change.Path,
                      LPropertyTextLibrary::WriteValue(*Property->Property, Property->Property->GetAddress(Property->Object))));
        }
    }
    return Lines;
}
