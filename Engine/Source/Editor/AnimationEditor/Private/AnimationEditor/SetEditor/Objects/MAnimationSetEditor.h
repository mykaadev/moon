#pragma once

#include "AnimationEditor/SetEditor/Types/FSetEditorData.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/AssetEditors/Objects/MFileAssetEditor.h"

// Shows and changes an animation set in its tab
class MAnimationSetEditor final : public MFileAssetEditor
{
public: // Functions
    /** The editor of the set Asset in InEditor */
    MAnimationSetEditor(class IEditorContext& InEditor, FAssetId Asset);

    /** True once a change is done; a drag of the mouse saves when it ends */
    [[nodiscard]] bool HasChange() const override { return MFileAssetEditor::HasChange() && !Data.Timeline.IsChanging() && Data.BoxHeld == 0; }

    /** Plays the chosen sequence from its start */
    [[nodiscard]] TResult<FString> Play() override;

    /** Chooses the sequence Name */
    [[nodiscard]] TResult<void> Select(FStringView Name) override;

    /** Draws the picture of the model */
    void Render(class MRenderer& Renderer) override;

private: // Functions
    [[nodiscard]] TResult<void> ReadText(const FString& Text) override;

    [[nodiscard]] TResult<FString> WriteText(const FString& Before) override;

    void DrawFile(FVector2 Size) override;

    void DrawFileFields(class WAssetFieldsWidget& Fields) override;

    /** Draws the fields of the chosen picture; those of a new one when the set does not have it itself */
    void DrawPicture(WAssetFieldsWidget& Fields, const struct FPropertyGridContext& Context);

private: // Variables
    /** The editor it is in */
    IEditorContext& Editor;

    /** The state of the window */
    FSetEditorData Data;
};
