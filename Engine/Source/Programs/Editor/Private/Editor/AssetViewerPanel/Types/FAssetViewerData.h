#pragma once

#include "Assets/Materials/Types/FMaterial.h"
#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetMeta.h"
#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"
#include "Editor/GraphEditor/Objects/MGraphAssetEditor.h"
#include "Editor/AssetViewerPanel/Types/AssetViewerPanelTypes.h"
#include "Editor/ViewportPanel/Types/FViewportData.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"
#include "EditorFramework/AssetEditors/Types/FAssetFieldsData.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Objects/MWorld.h"

// The state of one open asset's tab: the one source of truth, written by its library
struct FAssetViewerData final
{
    /** The asset shown; invalid before one is opened */
    FAssetId Asset;

    /** The type of the asset shown */
    FName Type;

    /** A world with only the asset's mesh, or a ball of its material; none for other types */
    TUniquePtr<MWorld> Preview;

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

    /** What the head of the shown asset's file says, with how a mesh or a texture is imported */
    FAssetMeta Meta;

    /** True while Meta has a change that the file does not have yet, such as while a value is dragged */
    bool bImportChanged = false;

    /** The shown material's values; unset for other types or when unreadable */
    TOptional<FMaterial> Material;

    /** The values that Material gets from the one it is based on, or those of a new material */
    FMaterial MaterialBase;

    /** True while Material has a change that its file does not have yet */
    bool bMaterialChanged = false;

    /** The values that have a name in the graph of the material: as this material has them, and as they are without a change */
    TArray<FMaterialValue> GraphValues;
    TArray<FMaterialValue> GraphDefaults;

    /** True while a material shows the nodes of its graph, and what shows them */
    bool bShowGraph = false;
    TUniquePtr<MGraphAssetEditor> GraphEditor;

    /** True while the preview shows a graph as it is being changed, before its file has the change */
    bool bGraphChanging = false;

    /** How wide the picture beside a graph is, in UI pixels */
    float PictureWidth = 330.0f;

    /** The count of reloaded assets that Material was read at */
    uint32 MaterialReadAt = 0;

    /** What a material is shown on */
    EMaterialShape Shape = EMaterialShape::Sphere;

    /** The mesh of the project a material is shown on, when Shape is Mesh */
    FAssetId ShapeMesh;

    /** True while a material is lit as the open scene is */
    bool bSceneLight = false;

    /** True while squares are drawn behind a material */
    bool bShowChecker = false;

    /** True while only the values that differ from the base show */
    bool bChangedOnly = false;

    /** The editor that a module gives the asset's type; null for what the viewer shows itself */
    TUniquePtr<MAssetEditor> AssetEditor;

    /** The size of the asset's file in bytes; unset when it cannot be read */
    TOptional<uint64> FileBytes;

    /** What uses the asset, read when it opens and again after each change */
    FAssetUsers Users;

    /** The change count Users was read at */
    uint64 ReferencesAt = 0;

    /** The state of the facts column: its search and folded sections */
    FAssetFieldsData Fields;

    /** A frame cache remade each frame: the collision, socket and bounds lines, points and names */
    TArray<FDebugShape> Shapes;
};
