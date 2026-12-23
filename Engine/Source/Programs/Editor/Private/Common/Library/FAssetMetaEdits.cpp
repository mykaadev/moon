#include "Common/Library/FAssetMetaEdits.h"

#include "Application/MApplication.h"
#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "MEditor.h"
#include "Transactions/Library/FFileEdits.h"

TResult<void> FAssetMetaEdits::Change(
    MEditor& Editor, const FAssetId& Asset, FStringView Title, const TFunction<void(FAssetMeta& Meta)>& Edit)
{
    MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Asset);
    if (Entry == nullptr)
    {
        return MakeError("The asset is gone.");
    }
    ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
    FFileEdit File;
    File.Path = Entry->File;
    File.bHead = true;
    File.Asset = Asset;
    const TResult<FString> Before = FAssetFile::LoadHead(File.Path);
    ENGINE_RETURN_IF_ERROR(Before);
    TResult<FAssetMeta> Meta = FAssetFile::LoadMeta(File.Path);
    ENGINE_RETURN_IF_ERROR(Meta);
    Edit(*Meta);
    ENGINE_RETURN_IF_ERROR(FAssetFile::SaveMeta(File.Path, *Meta));
    const TResult<FString> After = FAssetFile::LoadHead(File.Path);
    ENGINE_RETURN_IF_ERROR(After);
    if (*Before != *After)
    {
        File.Before = *Before;
        File.After = *After;
        FFileEdits::Record(Editor.GetTransactions(), Title, EChangeSource::Editor, {File}, &Registry);
        Registry.PollSoon();
    }
    return {};
}
