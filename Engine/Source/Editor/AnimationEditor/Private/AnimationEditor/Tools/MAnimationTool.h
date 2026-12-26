#pragma once

#include "AnimationEditor/Sheets/Types/FSheetDialogData.h"
#include "Core/Commands/Types/CommandsTypes.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// Shows Animators in the viewport while the game does not run, and makes animations of the rows of a sheet
class MAnimationTool final : public MEditorTool
{
public: // Functions
    /** The tool of InEditor */
    explicit MAnimationTool(class IEditorContext& InEditor);

    /** Changes Sprite to what the Animator of Entity, or of its parent, shows */
    bool ShowSprite(FEntity Entity, float Seconds, struct CSpriteComponent& Sprite) const override;

    /** Draws the dialog that makes animations */
    void DrawOverlay() override;

    /** The tool's id */
    static constexpr FName ToolId = FName("Animation");

private: // Functions
    /** Adds the commands whose names start with animation */
    void RegisterCommands();

    /** Opens the dialog for the texture that Arguments name */
    TResult<FCommandResult> OpenSheet(const class FCommandArguments& Arguments);

    /** Makes the animations that Arguments describe */
    TResult<FCommandResult> MakeAnimations(const FCommandArguments& Arguments);

private: // Variables
    /** The editor it is in */
    IEditorContext& Editor;

    /** The dialog that makes animations */
    FSheetDialogData Sheet;
};
