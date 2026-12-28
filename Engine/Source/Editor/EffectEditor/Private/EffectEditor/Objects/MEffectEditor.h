#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/AssetEditors/Objects/MFileAssetEditor.h"
#include "EffectEditor/Types/FEffectEditorData.h"

// Shows and changes an effect in its tab
class MEffectEditor final : public MFileAssetEditor
{
public: // Functions
    /** The editor of the effect Asset in InEditor */
    MEffectEditor(class IEditorContext& InEditor, FAssetId Asset);

    /** True once a change is done; a drag of the mouse saves when it ends */
    [[nodiscard]] bool HasChange() const override { return MFileAssetEditor::HasChange() && !Data.Timeline.IsChanging(); }

    /** Plays the effect from its start */
    [[nodiscard]] TResult<FString> Play() override;

    /** Chooses the emitter Name */
    [[nodiscard]] TResult<void> Select(FStringView Name) override;

    /** Draws the picture of the preview */
    void Render(class MRenderer& Renderer) override;

private: // Functions
    [[nodiscard]] TResult<void> ReadText(const FString& Text) override;

    [[nodiscard]] TResult<FString> WriteText(const FString& Before) override;

    void DrawFile(FVector2 Size) override;

    void DrawFileFields(class WAssetFieldsWidget& Fields) override;

private: // Variables
    /** The editor it is in */
    IEditorContext& Editor;

    /** The state of the window */
    FEffectEditorData Data;
};
