#include "Common/Library/FEntityEdits.h"

#include "Application/MApplication.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Components/Library/FEntityProperties.h"
#include "MEditor.h"
#include "PlayChanges/Library/FPlayChanges.h"
#include "Reflection/Library/FPropertyText.h"
#include "Transactions/MTransactions.h"
#include "UI/Widgets/SUI.h"

void FEntityEdits::Record(TOptional<FEntityEdit>& Edit, MEditor& Editor, MEntity Entity, const TArray<MEntity>& Others, FStringView Title,
    FEntityChange Change)
{
    // A panel writes the values itself, so the world hears of the change here, in play too
    Entity.MarkChanged();
    for (const MEntity Other : Others)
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

void FEntityEdits::Cancel(TOptional<FEntityEdit>& Edit, MEditor& Editor)
{
    if (Edit.IsSet())
    {
        Edit.Reset();
        (void)Editor.GetTransactions().Cancel();
    }
}

void FEntityEdits::End(TOptional<FEntityEdit>& Edit, MEditor& Editor)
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

void FEntityEdits::EndFrame(TOptional<FEntityEdit>& Edit, MEditor& Editor, bool bFieldHeld)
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
    if (SUI::IsShortcutPressed("Esc", true))
    {
        Cancel(Edit, Editor);
    }
    else
    {
        End(Edit, Editor);
    }
}

void FEntityEdits::SetActive(MEditor& Editor, MEntity Entity, bool bActive)
{
    if (Editor.IsPlaying())
    {
        Entity.SetActive(bActive);
        return;
    }
    (void)Editor.RunCommand("entity.setActive",
        MCommandArguments()
            .SetArgument("entity", FWorldCommands::GetReference(Entity))
            .SetArgument("active", bActive ? "true" : "false"));
}

FEntityEdit FEntityEdits::Begin(MEditor& Editor, MEntity Entity, const TArray<MEntity>& Others, FStringView Title)
{
    FEntityEdit Edit;
    Edit.Entity = Entity;
    Edit.Others = Others;
    Edit.bPlaying = Editor.IsPlaying();
    if (Edit.bPlaying)
    {
        return Edit;
    }
    Edit.Reference = FWorldCommands::GetReference(Entity);
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(Title, EChangeSource::Editor);
    Transactions.Modify(Entity);
    for (const MEntity Other : Others)
    {
        Transactions.Modify(Other);
    }
    return Edit;
}

void FEntityEdits::NotePlay(MEditor& Editor, const FEntityEdit& Ended)
{
    for (const FEntityChange& Change : Ended.Changes)
    {
        FPlayChanges::Note(Editor, Ended.Entity, Change.Path);
        for (const MEntity Other : Ended.Others)
        {
            FPlayChanges::Note(Editor, Other, Change.Path);
        }
    }
}

TArray<FString> FEntityEdits::GetChangeCommands(MEditor& Editor, const FEntityEdit& Ended)
{
    TArray<FString> Lines;
    TArray<MEntity> Edited = {Ended.Entity};
    Edited.Append(Ended.Others);
    TArray<FString> References = {Ended.Reference};
    References.Append(FWorldCommands::GetReferences(Ended.Others));
    for (int32 Index = 0; Index < Edited.Num(); ++Index)
    {
        const MEntity Target = Edited[Index];
        const FString& Reference = References[Index];
        if (!Target.IsValid())
        {
            continue;
        }
        for (const FEntityChange& Change : Ended.Changes)
        {
            const TResult<FPropertyTarget> Property =
                FEntityProperties::Find(Editor.GetApplication().GetComponentTypes(), Target, Change.Path);
            if (Property.IsError() || Property->Property->Type == EPropertyType::Struct)
            {
                continue;
            }
            Lines.Add(Change.bReset
                ? FString::Format("{} --entity={} --path={}", Change.bFromPrefab ? "prefab.revert" : "property.reset",
                      Reference, Change.Path)
                : FString::Format("property.set --entity={} --path={} --value={}", Reference, Change.Path,
                      FPropertyText::WriteValue(*Property->Property, Property->Property->GetAddress(Property->Object))));
        }
    }
    return Lines;
}
