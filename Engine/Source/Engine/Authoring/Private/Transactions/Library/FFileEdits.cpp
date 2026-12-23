#include "Transactions/Library/FFileEdits.h"

#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "Jobs/MJobSystem.h"
#include "Transactions/MScopedTransaction.h"

TResult<void> FFileEdits::Check(const TArray<FFileEdit>& Edits, bool bBack)
{
    for (const FFileEdit& Edit : Edits)
    {
        const TResult<FString> Text = ReadPart(Edit.Path, Edit.bHead);
        if (Text.IsError() || *Text != (bBack ? Edit.After : Edit.Before))
        {
            return MakeError("'{}' changed since then. Writing it now would lose that change, so nothing is changed.", Edit.Path);
        }
    }
    return {};
}

TResult<void> FFileEdits::Write(const TArray<FFileEdit>& Edits, bool bBack, MJobSystem* Jobs)
{
    TArray<TOptional<TResult<void>>> Results;
    Results.SetNum(Edits.Num());
    const auto WriteOne = [&Edits, &Results, bBack](int32 Index)
    {
        const FFileEdit& Edit = Edits[Index];
        Results[Index].Emplace(WritePart(Edit.Path, Edit.bHead, bBack ? Edit.Before : Edit.After));
        return Results[Index]->IsOk();
    };
    if (Jobs != nullptr)
    {
        Jobs->ParallelFor(Edits.Num(), 1, [&WriteOne](int32 Begin, int32 End, int32)
        {
            for (int32 Index = Begin; Index < End; ++Index)
            {
                (void)WriteOne(Index);
            }
        });
    }
    else
    {
        for (int32 Index = 0; Index < Edits.Num() && WriteOne(Index); ++Index)
        {
        }
    }

    // One that failed takes back those that were written
    const TOptional<TResult<void>>* const Failed = Results.FindByPredicate([](const TOptional<TResult<void>>& Result)
    {
        return Result.IsSet() && Result->IsError();
    });
    if (Failed == nullptr)
    {
        return {};
    }
    for (int32 Index = 0; Index < Edits.Num(); ++Index)
    {
        if (Results[Index].IsSet() && Results[Index]->IsOk())
        {
            (void)WritePart(Edits[Index].Path, Edits[Index].bHead, bBack ? Edits[Index].After : Edits[Index].Before);
        }
    }
    return **Failed;
}

TResult<void> FFileEdits::Change(MTransactions& Transactions, const MAssetRegistry& Assets, FStringView Title, EChangeSource Source,
    const FAssetEntry& Entry, FStringView After)
{
    const TResult<FString> Before = ReadPart(Entry.File, false);
    ENGINE_RETURN_IF_ERROR(Before);
    ENGINE_RETURN_IF_ERROR(WritePart(Entry.File, false, After));
    Record(Transactions, Title, Source, {FFileEdit(Entry.File, *Before, FString(After), false, Entry.Id)}, &Assets);
    return {};
}

void FFileEdits::Record(MTransactions& Transactions, FStringView Title, EChangeSource Source, TArray<FFileEdit> Edits,
    const MAssetRegistry* Assets, MJobSystem* Jobs)
{
    TArray<FFileEdit> Changed;
    for (FFileEdit& Edit : Edits)
    {
        if (Edit.Before != Edit.After)
        {
            Changed.Add(MoveTemp(Edit));
        }
    }
    if (Changed.IsEmpty())
    {
        return;
    }
    const auto WriteChecked = [Kept = MakeShared<TArray<FFileEdit>>(MoveTemp(Changed)), Assets, Jobs](bool bBack) -> TResult<void>
    {
        // An asset may have another name or folder since then
        for (FFileEdit& Edit : *Kept)
        {
            if (const FAssetEntry* const Entry = Assets != nullptr ? Assets->FindAsset(Edit.Asset) : nullptr)
            {
                Edit.Path = Entry->File;
            }
        }
        ENGINE_RETURN_IF_ERROR(Check(*Kept, bBack));
        return Write(*Kept, bBack, Jobs);
    };
    const MScopedTransaction Transaction(Transactions, Title, Source);
    FTransactionStep Step;
    Step.Undo = [WriteChecked]()
    {
        return WriteChecked(true);
    };
    Step.Redo = [WriteChecked]()
    {
        return WriteChecked(false);
    };
    Transactions.AddStep(MoveTemp(Step));
}

TResult<FString> FFileEdits::ReadPart(FStringView Path, bool bHead)
{
    if (!FAssetFile::IsAssetPath(Path))
    {
        return FFileSystem::ReadTextFile(Path);
    }
    return bHead ? FAssetFile::LoadHead(Path) : FAssetFile::LoadText(Path);
}

TResult<void> FFileEdits::WritePart(FStringView Path, bool bHead, FStringView Text)
{
    if (!FAssetFile::IsAssetPath(Path))
    {
        return FFileSystem::WriteTextFile(Path, Text);
    }
    return bHead ? FAssetFile::SaveHead(Path, Text) : FAssetFile::SaveData(Path, Text);
}
