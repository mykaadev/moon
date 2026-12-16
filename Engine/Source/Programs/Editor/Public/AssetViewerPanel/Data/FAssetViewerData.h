#pragma once

#include "Assets/FAssetId.h"
#include "Audio/MAudio.h"
#include "Commands/AuthoringCommandsTypes.h"
#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "Materials/Data/FMaterial.h"
#include "Meshes/Data/FMeshImportSettings.h"
#include "Strings/FName.h"
#include "ViewportPanel/Data/FViewportData.h"
#include "World/MWorld.h"

// The Asset Viewer's state: the one source of truth for the tool. Its library writes it; its
// panel reads it to draw
struct FAssetViewerData final
{
    /** The asset shown; invalid before one is opened */
    FAssetId Asset{};

    /** The type of the asset shown */
    FName Type{};

    /** A world with only the asset's mesh, or a ball of the asset's material, at the origin; none for other types */
    TUniquePtr<MWorld> Preview;

    /** The shown sound while it plays */
    FSoundHandle Hearing{};

    /** The viewer's camera, picture size and navigation */
    FViewportData View{};

    /** True while the grid is drawn on the ground */
    bool bShowGrid = true;

    /** True while the box around the mesh is drawn */
    bool bShowBounds = false;

    /** True while each socket is marked with a point, its axes and its name */
    bool bShowSockets = true;

    /** True once the view was fitted to the mesh, after it loaded */
    bool bFramed = false;

    /** How the shown mesh is imported, as its .meta file says */
    FMeshImportSettings Import{};

    /** The shown material's values, as its file and those it is based on say; unset for other types or when they cannot be read */
    TOptional<FMaterial> Material{};

    /** The values that Material gets from the one it is based on, or those of a new material */
    FMaterial MaterialBase{};

    /** True while Material has a change that its file does not have yet, such as while a slider is held */
    bool bMaterialChanged = false;

    /** The count of reloaded assets that Material was read at */
    uint32 MaterialReadAt = 0;

    /** The size of the asset's file in bytes; unset when it cannot be read */
    TOptional<uint64> FileBytes{};

    /** What points at the asset, read when it opens and again after each change */
    TArray<FAssetReference> References{};

    /** The change count References was read at */
    uint64 ReferencesAt = 0;

    /** The text the facts column is filtered by */
    FString Search{};

    /** The facts column's sections that are folded shut, by name */
    TArray<FString> Folded{};

    /** A frame cache, made again at the start of every frame: the lines, points and names drawn in the scene, which are the collision, sockets and bounds */
    TArray<FDebugShape> Shapes{};
};
