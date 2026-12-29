#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Graphs/Objects/MGraphPane.h"

// Shows on each node of a material graph what it gives. All of them are parts of one picture, which is drawn when the graph changed
class MMaterialPreviewPane final : public MGraphPane
{
public: // Functions
    /** For the window of the graph in the asset Asset */
    MMaterialPreviewPane(class IEditorContext& InEditor, FAssetId Asset);

    /** Lets go of the square */
    ~MMaterialPreviewPane() override;

    void Read(const class MGraph& Graph) override;

    void Update(struct FGraphPicture& Picture, FStringView Level) override;

    void Render(class MRenderer& Renderer) override;

private: // Constants
    /** The pixels of a node's part along each side: twice its size on the node, so that it is sharp when a person comes closer */
    static constexpr float CellSize = 144.0f;

private: // Functions
    /** Draws the picture of all nodes */
    void DrawPicture(class MRenderer& Renderer);

private: // Variables
    /** The editor */
    class IEditorContext& Editor;

    /** The graph and the material of the square, which no file has */
    FAssetId Shader;
    FAssetId Material;

    /** The nodes in the order of their cells: as the graph is now, and as the picture shows them */
    TArray<FString> Nodes;
    TArray<FString> ShownNodes;

    /** True when a node changes with the time */
    bool bMoves = false;

    /** The picture, and the material that it was drawn with */
    TUniquePtr<class ATextureAsset> Texture;
    TSharedPtr<const class AMaterialAsset> Drawn;

    /** The square and the scene that it is alone in; IndexNone until it is drawn first */
    TSharedPtr<class AStaticMeshAsset> Square;
    int32 Scene = IndexNone;
};
