#pragma once

#include "Commands/CommandsTypes.h"
#include "Panels/MEditorTool.h"
#include "Sheets/Data/FSheetDialogData.h"

// Shows Animators in the viewport while the game does not run, and makes animations of the rows of a sheet
class MAnimationTool final : public MEditorTool
{
public: // Functions
    /** The tool of InEditor */
    explicit MAnimationTool(class MEditorContext& InEditor);

    /** Changes Sprite to what the Animator of Entity, or of its parent, shows */
    bool ShowSprite(MEntity Entity, float Seconds, struct FSpriteComponent& Sprite) const override;

    /** Draws the dialog that makes animations */
    void DrawOverlay() override;

    /** The tool's id */
    static constexpr FName ToolId = FName("Animation");

private: // Functions
    /** Adds the commands animation.sheet and animation.make */
    void RegisterCommands();

    /** Opens the dialog for the texture that Arguments name */
    TResult<FCommandResult> OpenSheet(const class MCommandArguments& Arguments);

    /** Makes the animations that Arguments describe */
    TResult<FCommandResult> MakeAnimations(const MCommandArguments& Arguments);

private: // Variables
    /** The editor it is in */
    MEditorContext& Editor;

    /** The dialog that makes animations */
    FSheetDialogData Sheet;

    /** Where the sets are read from */
    class MAnimationSets& Sets;
};
