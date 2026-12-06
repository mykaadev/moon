#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "ViewportPanel/Data/FViewportData.h"
#include "World/MWorld.h"

// The Asset Viewer's state: the one source of truth for the tool, which only its library reads and writes
struct FAssetViewerData final
{
    /** The mesh asset shown; invalid before one is opened */
    FAssetId Asset{};

    /** A world with only the asset's mesh, at the origin */
    TUniquePtr<MWorld> Preview;

    /** The viewer's camera, picture size, navigation and shown grid and bounds, kept as the viewport keeps its own */
    FViewportData View{};

    /** True once the view was fitted to the mesh, after it loaded */
    bool bFramed = false;

    /** True while the table of the mesh's warnings is open */
    bool bShowWarnings = false;

    /** The lines and points drawn in the scene this frame: collision, sockets and bounds; made once a frame */
    TArray<FDebugShape> Shapes{};
};
