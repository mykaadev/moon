#include "Editor/Common/Libraries/LAssetMetaEditsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Authoring/Transactions/Objects/MHistory.h"
#include "Editor/Objects/MEditor.h"

TResult<void> LAssetMetaEditsLibrary::Change(
    MEditor& Editor, const FAssetId& Asset, FStringView Title, const TFunction<void(FAssetMeta& Meta)>& Edit)
{
    ENGINE_RETURN_IF_ERROR(LFileEditsLibrary::ChangeAssetHead(
        Editor.GetAssetHistory(Asset), Editor.GetApplication().GetSubsystem<MAssetRegistry>(), Title, Asset, Edit));
    return {};
}
