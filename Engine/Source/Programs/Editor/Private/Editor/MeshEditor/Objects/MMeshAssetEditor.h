#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Editor/ModelView/Objects/MModelView.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"

// The tab of one model: the model on its own, what it is made of, and a hint when it was imported at the wrong size
class MMeshAssetEditor final : public MAssetEditor
{
public: // Functions
    /** Opens the mesh InAsset in InEditor */
    MMeshAssetEditor(class MEditor& InEditor, FAssetId InAsset);

    void Read() override {}

    [[nodiscard]] bool HasChange() const override { return false; }

    [[nodiscard]] TResult<FString> Save() override { return FString(); }

    void AddFacts(TArray<FAssetFactSectionView>& Sections) const override;

    [[nodiscard]] bool HasShowMenu() const override { return true; }

    void DrawShowMenu() override { Model.DrawShowMenu(); }

    void DrawView(FVector2 Size) override { Model.Draw(Size); }

    void DrawFields(class WAssetFieldsWidget& Fields) override;

    void Render(class MRenderer& Renderer) override { Model.Render(Renderer); }

private: // Functions
    /** Imports the model again Factor times larger than now, which undo takes back; the text to show */
    [[nodiscard]] TResult<FString> Scale(float Factor);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The mesh */
    FAssetId Asset;

    /** Shows it */
    MModelView Model;
};
