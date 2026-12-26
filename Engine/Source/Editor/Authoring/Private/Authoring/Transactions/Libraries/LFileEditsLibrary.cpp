#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Transactions/Objects/MScopedTransaction.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"

TResult<void> LFileEditsLibrary::Check(const TArray<FFileEdit>& Edits, bool bBack)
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

TResult<void> LFileEditsLibrary::Write(const TArray<FFileEdit>& Edits, bool bBack, MJobSystem* Jobs)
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

TResult<FString> LFileEditsLibrary::ChangeAsset(MTransactions& Transactions, MAssetRegistry& Assets, FStringView Title, FAssetId Asset, FName Type,
    const TFunction<TResult<FString>(const FString& Before)>& MakeText)
{
    return ChangePart(Transactions, Assets, Title, Asset, false, [&Assets, Asset, Type, &MakeText](const FString& Before) -> TResult<FString>
    {
        ENGINE_RETURN_IF_ERROR(Assets.FindFile(Asset, Type));
        return MakeText(Before);
    });
}

TResult<FString> LFileEditsLibrary::ChangeAssetHead(MTransactions& Transactions, MAssetRegistry& Assets, FStringView Title, FAssetId Asset,
    const TFunction<void(FAssetMeta& Meta)>& Edit)
{
    return ChangePart(Transactions, Assets, Title, Asset, true, [&Assets, Asset, &Edit](const FString& Before) -> TResult<FString>
    {
        TResult<FAssetMeta> Meta = LAssetFileLibrary::ParseMeta(Before, Assets.FindAsset(Asset)->File);
        ENGINE_RETURN_IF_ERROR(Meta);
        Edit(*Meta);
        return LAssetFileLibrary::WriteMeta(*Meta);
    });
}

TResult<FString> LFileEditsLibrary::ChangePart(MTransactions& Transactions, MAssetRegistry& Assets, FStringView Title, FAssetId Asset, bool bHead,
    const TFunction<TResult<FString>(const FString& Before)>& MakeText)
{
    const FAssetEntry* const Entry = Assets.FindAsset(Asset);
    if (Entry == nullptr)
    {
        return MakeError("The asset is gone.");
    }
    ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
    const TResult<FString> Before = ReadPart(Entry->File, bHead);
    ENGINE_RETURN_IF_ERROR(Before);
    const TResult<FString> After = MakeText(*Before);
    ENGINE_RETURN_IF_ERROR(After);
    ENGINE_RETURN_IF_ERROR(WritePart(Entry->File, bHead, *After));
    const FString Name = MAssetRegistry::GetDisplayName(*Entry);
    Record(Transactions, Title.IsEmpty() ? FString::Format("Change {}", Name) : FString(Title), EChangeSource::Editor,
        {FFileEdit(Entry->File, *Before, *After, bHead, Asset)}, &Assets);
    Assets.PollSoon();
    return FString::Format("Saved {}.", Name);
}

void LFileEditsLibrary::Record(MTransactions& Transactions, FStringView Title, EChangeSource Source, TArray<FFileEdit> Edits,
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

TResult<FString> LFileEditsLibrary::ReadPart(FStringView Path, bool bHead)
{
    if (!LAssetFileLibrary::IsAssetPath(Path))
    {
        return LFileSystemLibrary::ReadTextFile(Path);
    }
    return bHead ? LAssetFileLibrary::LoadHead(Path) : LAssetFileLibrary::LoadText(Path);
}

TResult<void> LFileEditsLibrary::WritePart(FStringView Path, bool bHead, FStringView Text)
{
    if (!LAssetFileLibrary::IsAssetPath(Path))
    {
        return LFileSystemLibrary::WriteTextFile(Path, Text);
    }
    return bHead ? LAssetFileLibrary::SaveHead(Path, Text) : LAssetFileLibrary::SaveData(Path, Text);
}
