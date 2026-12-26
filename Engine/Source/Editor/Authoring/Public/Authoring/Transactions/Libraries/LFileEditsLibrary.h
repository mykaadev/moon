#pragma once

#include "Authoring/Transactions/Types/TransactionsTypes.h"
#include "Core/CoreMinimal.h"

// Text file changes that undo can take back, an asset file's data or head; files changed by other programs are left alone
class LFileEditsLibrary final
{
public: // Functions
    LFileEditsLibrary() = delete;

    /** Fails when a file of Edits no longer holds its before text, or after with bBack */
    [[nodiscard]] static TResult<void> Check(const TArray<FFileEdit>& Edits, bool bBack);

    /**
     * Writes each edit's after text, or its before text with bBack; failures restore the others.
     * With Jobs it writes many files at the same time, and then each edit must be of another file
     */
    [[nodiscard]] static TResult<void> Write(const TArray<FFileEdit>& Edits, bool bBack, class MJobSystem* Jobs = nullptr);

    /**
     * Gives Asset, of the type Type, the data that MakeText makes of its data now, as a change by the editor that undo takes back.
     * Title names it, or is empty for "Change" and the asset's name. The text to show, or why nothing changed
     */
    [[nodiscard]] static TResult<FString> ChangeAsset(class MTransactions& Transactions, class MAssetRegistry& Assets, FStringView Title,
        FAssetId Asset, FName Type, const TFunction<TResult<FString>(const FString& Before)>& MakeText);

    /** Runs Edit on the head of Asset, whatever its type, and saves it as ChangeAsset does */
    [[nodiscard]] static TResult<FString> ChangeAssetHead(class MTransactions& Transactions, class MAssetRegistry& Assets,
        FStringView Title, FAssetId Asset, const TFunction<void(struct FAssetMeta& Meta)>& Edit);

    /**
     * Keeps already-written Edits in Transactions as a change titled Title. Undo and redo find the files of assets in Assets,
     * wherever they moved, and write with Jobs, as Write does
     */
    static void Record(class MTransactions& Transactions, FStringView Title, EChangeSource Source, TArray<FFileEdit> Edits,
        const class MAssetRegistry* Assets = nullptr, class MJobSystem* Jobs = nullptr);

    /** The text of Path that an edit changes: an asset file's head or data, or another file whole */
    [[nodiscard]] static TResult<FString> ReadPart(FStringView Path, bool bHead);

    /** Writes Text as the part of Path that ReadPart reads */
    [[nodiscard]] static TResult<void> WritePart(FStringView Path, bool bHead, FStringView Text);

private: // Functions
    /** Changes the head of Asset, or its data, to what MakeText makes of it now */
    [[nodiscard]] static TResult<FString> ChangePart(class MTransactions& Transactions, class MAssetRegistry& Assets, FStringView Title,
        FAssetId Asset, bool bHead, const TFunction<TResult<FString>(const FString& Before)>& MakeText);
};
