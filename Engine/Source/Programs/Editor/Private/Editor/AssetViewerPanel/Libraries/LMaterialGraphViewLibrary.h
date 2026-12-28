#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Editor/AssetViewerPanel/Types/FAssetViewerData.h"

// The graph of a material in its tab, and the preview of a material graph in its own
class LMaterialGraphViewLibrary final
{
public: // Functions
    LMaterialGraphViewLibrary() = delete;

    /** True for a type that the tab shows on a shape: a material, or a graph that makes one */
    [[nodiscard]] static bool IsSurface(FName Type);

    /** The material that the preview shows: the asset itself, or one made in code of the graph that is open */
    [[nodiscard]] static FAssetId MakePreviewMaterial(const FAssetViewerData& Data, class MEditor& Editor);

    /** Shows the nodes of the material's graph, or its values for false. A material without a graph gets one that looks the same; the text to show */
    [[nodiscard]] static TResult<FString> Show(FAssetViewerData& Data, class MEditor& Editor, bool bGraph);

    /** Gives the material Material a graph of its own beside it, which looks as the material did; the text to show */
    [[nodiscard]] static TResult<FString> MakeGraph(class MEditor& Editor, FAssetId Material);

    /** True for a solid material that is made of a graph */
    [[nodiscard]] static bool HasGraph(const FAssetViewerData& Data)
    {
        return Data.Material.IsSet() && Data.Material->Graph.IsValid() && Data.Material->Kind != EMaterialKind::Water;
    }

    /** What shows the nodes in the tab now; null for none */
    [[nodiscard]] static MGraphAssetEditor* GetShown(const FAssetViewerData& Data);

    /** Follows the files, and shows a graph that is being changed in the preview */
    static void Refresh(FAssetViewerData& Data, class MEditor& Editor);

    /** Reads the named values of the material's graph into Data */
    static void ReadValues(FAssetViewerData& Data, class MEditor& Editor);

    /** Puts the changed values of the graph into Data.Material, which keeps only those that differ from the graph's */
    static void KeepValues(FAssetViewerData& Data);
};
