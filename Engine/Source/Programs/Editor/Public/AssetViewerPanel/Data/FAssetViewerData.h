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

// The Asset Viewer's state: the one source of truth for the tool. Its library writes it; its
// panel reads it to draw
struct FAssetViewerData final
{
    /** The asset shown; invalid before one is opened */
    FAssetId Asset;

    /** The type of the asset shown */
    FName Type;

    /** A world with only the asset's mesh, or a ball of the asset's material, at the origin; none for other types */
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

    /** The size of the mesh that the view was fitted to, in centimeters; zero before it loaded. Another size, as after an
     *  import at another scale, fits the view again */
    FVector FramedSize;

    /** What the shown asset's .meta file says, with how a mesh or a texture is imported */
    FAssetMeta Meta;

    /** True while Meta has a change that the file does not have yet, such as while a value is dragged */
    bool bImportChanged = false;

    /** The shown material's values, as its file and those it is based on say; unset for other types or when they cannot be read */
    TOptional<FMaterial> Material;

    /** The values that Material gets from the one it is based on, or those of a new material */
    FMaterial MaterialBase;

    /** True while Material has a change that its file does not have yet, such as while a slider is held */
    bool bMaterialChanged = false;

    /** The count of reloaded assets that Material was read at */
    uint32 MaterialReadAt = 0;

    /** The shown .input file, for changing it; without an asset for other types */
    FInputEditorData Input;

    /** The size of the asset's file in bytes; unset when it cannot be read */
    TOptional<uint64> FileBytes;

    /** What points at the asset, read when it opens and again after each change */
    TArray<FAssetReference> References;

    /** The change count References was read at */
    uint64 ReferencesAt = 0;

    /** The text the facts column is filtered by */
    FString Search;

    /** The facts column's sections that are folded shut, by name */
    TArray<FString> Folded;

    /** A frame cache, made again at the start of every frame: the lines, points and names drawn in the scene, which are the collision, sockets and bounds */
    TArray<FDebugShape> Shapes;
};
