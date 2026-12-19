#include "Transactions/Library/FFileEdits.h"

#include "Assets/Library/FAssetFile.h"
#include "FileSystem/Library/FFileSystem.h"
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

TResult<void> FFileEdits::Write(const TArray<FFileEdit>& Edits, bool bBack)
{
    for (int32 Index = 0; Index < Edits.Num(); ++Index)
    {
        const TResult<void> Written = WritePart(Edits[Index].Path, Edits[Index].bHead, bBack ? Edits[Index].Before : Edits[Index].After);
        if (Written.IsOk())
        {
            continue;
        }
        for (int32 Earlier = 0; Earlier < Index; ++Earlier)
        {
            (void)WritePart(Edits[Earlier].Path, Edits[Earlier].bHead, bBack ? Edits[Earlier].After : Edits[Earlier].Before);
        }
        return Written;
    }
    return {};
}

TResult<void> FFileEdits::Change(
    MTransactions& Transactions, FStringView Title, EChangeSource Source, FStringView Path, FStringView After)
{
    const TResult<FString> Before = ReadPart(Path, false);
    ENGINE_RETURN_IF_ERROR(Before);
    ENGINE_RETURN_IF_ERROR(WritePart(Path, false, After));
    FFileEdit Edit;
    Edit.Path = FString(Path);
    Edit.Before = *Before;
    Edit.After = FString(After);
    Record(Transactions, Title, Source, {Edit});
    return {};
}

void FFileEdits::Record(MTransactions& Transactions, FStringView Title, EChangeSource Source, TArray<FFileEdit> Edits)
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
    const auto WriteChecked = [Changed = MoveTemp(Changed)](bool bBack) -> TResult<void>
    {
        ENGINE_RETURN_IF_ERROR(Check(Changed, bBack));
        return Write(Changed, bBack);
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
