#pragma once

#include "Assets/Data/FAssetMeta.h"
#include "Assets/FAssetId.h"
#include "Audio/MAudio.h"
#include "Commands/AuthoringCommandsTypes.h"
#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "InputEditor/Data/FInputEditorData.h"
#include "Materials/Data/FMaterial.h"
#include "Strings/FName.h"
#include "ViewportPanel/Data/FViewportData.h"
#include "World/MWorld.h"

// The Asset Viewer's state: the one source of truth, written by its library
struct FAssetViewerData final
{
    /** The asset shown; invalid before one is opened */
    FAssetId Asset;

    /** The type of the asset shown */
    FName Type;

    /** A world with only the asset's mesh, or a ball of its material; none for other types */
    TUniquePtr<MWorld> Preview;

    /** The shown sound while it plays */
    FSoundHandle Hearing;

    /** The viewer's camera, picture size and navigation */
    FViewportData View;

    /** True while the grid is drawn on the ground */
    bool bShowGrid = true;

    /** True while the box around the mesh is drawn */
    bool bShowBounds = false;

    /** True while each socket is marked with a point, its axes and its name */
    bool bShowSockets = true;

    /** The size of the mesh the view was fitted to, in centimeters; zero before it loaded */
    FVector FramedSize;

    /** What the shown asset's .meta file says, with how a mesh or a texture is imported */
    FAssetMeta Meta;

    /** True while Meta has a change that the file does not have yet, such as while a value is dragged */
    bool bImportChanged = false;

    /** The shown material's values; unset for other types or when unreadable */
    TOptional<FMaterial> Material;

    /** The values that Material gets from the one it is based on, or those of a new material */
    FMaterial MaterialBase;

    /** True while Material has a change that its file does not have yet */
    bool bMaterialChanged = false;

    /** The count of reloaded assets that Material was read at */
    uint32 MaterialReadAt = 0;

    /** The shown .input file, for changing it; without an asset for other types */
    FInputEditorData Input;

    /** The size of the asset's file in bytes; unset when it cannot be read */
    TOptional<uint64> FileBytes;

    /** What uses the asset, read when it opens and again after each change */
    FAssetUsers Users;

    /** The change count Users was read at */
    uint64 ReferencesAt = 0;

    /** The text the facts column is filtered by */
    FString Search;

    /** The facts column's sections that are folded shut, by name */
    TArray<FString> Folded;

    /** A frame cache remade each frame: the collision, socket and bounds lines, points and names */
    TArray<FDebugShape> Shapes;
};
