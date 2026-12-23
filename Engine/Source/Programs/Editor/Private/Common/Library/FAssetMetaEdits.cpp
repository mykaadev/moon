#include "Common/Library/FAssetMetaEdits.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "MEditor.h"
#include "Transactions/Library/FFileEdits.h"

TResult<void> FAssetMetaEdits::Change(
    MEditor& Editor, const FAssetId& Asset, FStringView Title, const TFunction<void(FAssetMeta& Meta)>& Edit)
{
    ENGINE_RETURN_IF_ERROR(FFileEdits::ChangeAssetHead(
        Editor.GetTransactions(), Editor.GetApplication().GetSubsystem<MAssetRegistry>(), Title, Asset, Edit));
    return {};
}
