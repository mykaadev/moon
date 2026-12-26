#pragma once

#include "AnimationEditor/SetEditor/Types/FSetEditorData.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"

// Shows and changes an animation set in its tab
class MAnimationSetEditor final : public MAssetEditor
{
public: // Functions
    /** The editor of the set Asset in InEditor */
    MAnimationSetEditor(class IEditorContext& InEditor, FAssetId Asset);

    /** Reads the file again */
    void Read() override;

    /** True once a change is done; a drag of the mouse saves when it ends */
    [[nodiscard]] bool HasChange() const override { return Data.bChanged && !Data.Timeline.IsChanging() && Data.BoxHeld == 0; }

    /** Writes the set into its file */
    [[nodiscard]] TResult<FString> Save() override;

    /** Plays the chosen sequence from its start */
    [[nodiscard]] TResult<FString> Play() override;

    /** Chooses the sequence Name */
    [[nodiscard]] TResult<void> Select(FStringView Name) override;

    /** Draws the window */
    void DrawView(FVector2 Size) override;

    /** Draws the fields of what is chosen, and those of the set */
    void DrawFields(class WAssetFieldsWidget& Fields) override;

    /** Draws the picture of the model */
    void Render(class MRenderer& Renderer) override;

private: // Functions
    /** Draws the fields of the chosen picture; those of a new one when the set does not have it itself */
    void DrawPicture(WAssetFieldsWidget& Fields, const struct FPropertyGridContext& Context);

private: // Variables
    /** The editor it is in */
    IEditorContext& Editor;

    /** The state of the window */
    FSetEditorData Data;
};
