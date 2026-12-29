#pragma once

#include "Assets/Materials/Types/FMaterial.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Editor/GraphEditor/Objects/MGraphAssetEditor.h"
#include "Editor/MaterialEditor/Types/EMaterialShape.h"
#include "Editor/ModelView/Objects/MModelView.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"

// The tab of a material, and of a graph that materials are made of: it shows on a shape, with its values or the nodes of its graph
class MMaterialAssetEditor final : public MAssetEditor
{
public: // Functions
    /** Opens the material or the material graph InAsset in InEditor */
    MMaterialAssetEditor(class MEditor& InEditor, FAssetId InAsset);

    /** Saves a graph of the material that is still open */
    ~MMaterialAssetEditor() override;

    void Read() override;

    [[nodiscard]] bool HasChange() const override;

    [[nodiscard]] TResult<FString> Save() override;

    [[nodiscard]] bool Holds(FAssetId InAsset) const override { return Graph.IsValid() && Graph->GetAsset() == InAsset; }

    [[nodiscard]] TResult<void> Select(FStringView Name) override;

    void Update() override;

    void DrawBar() override;

    [[nodiscard]] bool HasShowMenu() const override { return true; }

    void DrawShowMenu() override { Model.DrawShowMenu(); }

    void DrawView(FVector2 Size) override;

    void DrawFields(class WAssetFieldsWidget& Fields) override;

    void Render(class MRenderer& Renderer) override;

private: // Functions
    /** Reads the values of the material, and those of the one it is based on */
    void ReadValues();

    /** Writes the changed values into the file of the material; the text to show */
    [[nodiscard]] TResult<FString> SaveValues();

    /** Reads the values that have a name in the graph of the material */
    void ReadGraphValues();

    /** Puts the changed values of the graph into the material, which keeps only those that differ from the graph's */
    void KeepGraphValues();

    /** Shows the nodes of the material's graph, or its values for false. A material without a graph gets one that looks the same; the text to show */
    [[nodiscard]] TResult<FString> ShowGraph(bool bGraph);

    /** Opens, changes or closes the graph as the material names it now */
    void FollowGraph();

    /** Shows the material on InShape, or on the project's Mesh */
    void ShowOn(EMaterialShape InShape, FAssetId Mesh = {});

    /** The switch between the values of the material and its graph */
    void DrawGraphSwitch();

    /** Draws the values of the material */
    void DrawValues(WAssetFieldsWidget& Fields);

    /** Draws the named values of its graph; true when one changed */
    [[nodiscard]] bool DrawGraphValues(WAssetFieldsWidget& Fields, const struct FPropertyGridContext& Context, float Width);

    /** True for a solid material that is made of a graph */
    [[nodiscard]] bool HasGraph() const;

    /** The name of the asset */
    [[nodiscard]] FString GetName() const;

    /** The corners and triangles of a Shape that is made in code */
    [[nodiscard]] static FMeshData MakeShape(EMaterialShape Shape);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The material or the graph */
    FAssetId Asset;

    /** True for the tab of a graph, which has no values of a material */
    bool bGraphAsset = false;

    /** The values of the material; unset for a graph, or when the file cannot be read */
    TOptional<FMaterial> Material;

    /** The values that Material gets from the one it is based on, or those of a new material */
    FMaterial Base;

    /** True while Material has a change that its file does not have yet */
    bool bChanged = false;

    /** The count of reloaded assets that Material was read at */
    uint32 ReadAt = 0;

    /** The values that have a name in the graph of the material: as this material has them, and as they are without a change */
    TArray<FMaterialValue> GraphValues;
    TArray<FMaterialValue> GraphDefaults;

    /** True while only the values that differ from the base show */
    bool bChangedOnly = false;

    /** What shows the nodes of the graph; null while a material shows its values */
    TUniquePtr<MGraphAssetEditor> Graph;

    /** True while the picture shows a graph as it is being changed, before its file has the change */
    bool bGraphChanging = false;

    /** How wide the picture beside a graph is, in UI pixels */
    float PictureWidth = 330.0f;

    /** What the material is shown on, and the mesh of the project for EMaterialShape::Mesh */
    EMaterialShape Shape = EMaterialShape::Sphere;
    FAssetId ShapeMesh;

    /** Shows it */
    MModelView Model;
};
