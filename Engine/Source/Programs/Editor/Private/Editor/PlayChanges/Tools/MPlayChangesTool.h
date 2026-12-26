#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/PlayChanges/Types/FPlayChangesData.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "World/Types/FEntity.h"

// The values changed while the game plays, as a tool offered after Stop
class MPlayChangesTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.PlayChanges");

    /** The play changes of InEditor, none yet */
    explicit MPlayChangesTool(class MEditor& InEditor);

    /** Sees Play and Stop */
    void Update() override;

    /** Notes that a person set the property Path of Entity; does nothing unless the game plays */
    void Note(FEntity Entity, FStringView Path);

private: // Functions
    /** Registers the command play.keep */
    void RegisterCommands();

    /** The noted values that differ from the scene's now */
    [[nodiscard]] TArray<FPlayChange> GetDifferent();

    /** Sets the noted values in the scene, as one undo step */
    TResult<struct FCommandResult> Keep();

    /** Asks with a notice whether to keep the values, when there are any */
    void Offer();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The noted values */
    FPlayChangesData Data;
};
