#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"
#include "EffectEditor/Types/FEffectEditorData.h"

// Shows and changes an effect in its tab
class MEffectEditor final : public MAssetEditor
{
public: // Functions
    /** The editor of the effect Asset in InEditor */
    MEffectEditor(class IEditorContext& InEditor, FAssetId Asset);

    /** Reads the file again */
    void Read() override;

    /** True once a change is done; a drag of the mouse saves when it ends */
    [[nodiscard]] bool HasChange() const override { return Data.bChanged && !Data.Timeline.IsChanging(); }

    /** Writes the effect into its file */
    [[nodiscard]] TResult<FString> Save() override;

    /** Plays the effect from its start */
    [[nodiscard]] TResult<FString> Play() override;

    /** Chooses the emitter Name */
    [[nodiscard]] TResult<void> Select(FStringView Name) override;

    /** Draws the preview and the timeline */
    void DrawView(FVector2 Size) override;

    /** Draws the modules of the chosen emitter, and the fields of the effect */
    void DrawFields(class WAssetFieldsWidget& Fields) override;

    /** Draws the picture of the preview */
    void Render(class MRenderer& Renderer) override;

private: // Variables
    /** The editor it is in */
    IEditorContext& Editor;

    /** The state of the window */
    FEffectEditorData Data;
};
