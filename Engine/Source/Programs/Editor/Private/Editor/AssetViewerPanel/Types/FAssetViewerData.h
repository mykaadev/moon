#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetMeta.h"
#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Authoring/Transactions/Objects/MHistory.h"
#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"
#include "EditorFramework/AssetEditors/Types/FAssetFieldsData.h"

// The state of one open asset's tab, which is the same for each type: what one type alone needs is in its editor
struct FAssetViewerData final
{
    /** The asset shown; invalid before one is opened */
    FAssetId Asset;

    /** What undo takes back in the tab: each change of the asset's file since it opened */
    MHistory History;

    /** The type of the asset shown */
    FName Type;

    /** What shows and changes it; null for a type that has none */
    TUniquePtr<MAssetEditor> AssetEditor;

    /** What the head of the shown asset's file says, with how a mesh or a texture is imported */
    FAssetMeta Meta;

    /** True while Meta has a change that the file does not have yet, such as while a value is dragged */
    bool bImportChanged = false;

    /** The size of the asset's file in bytes; unset when it cannot be read */
    TOptional<uint64> FileBytes;

    /** What uses the asset, read when it opens and again after each change */
    FAssetUsers Users;

    /** The change counts of the scene and the tab that Users was read at, together */
    uint64 ReferencesAt = 0;

    /** The state of the facts column: its search and folded sections */
    FAssetFieldsData Fields;
};
