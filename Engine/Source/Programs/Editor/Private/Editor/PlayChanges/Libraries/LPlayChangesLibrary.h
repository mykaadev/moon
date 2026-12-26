#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/PlayChanges/Types/FPlayChangesData.h"
#include "World/Types/FEntity.h"

// Keeps values a person tunes while the game plays, and offers to keep them after Stop
class LPlayChangesLibrary final
{
public: // Functions
    LPlayChangesLibrary() = delete;

    /** Registers the command play.keep with Tool */
    static void RegisterCommands(class MEditorTool& Tool, class MEditor& Editor);

    /** Sees Play, which forgets the old values, and Stop, which offers the new ones; once a frame */
    static void Update(class MEditor& Editor);

    /** Notes that a person set the property Path of Entity; does nothing unless the game plays */
    static void Note(class MEditor& Editor, FEntity Entity, FStringView Path);

private: // Functions
    /** The noted values that differ from the scene's now */
    [[nodiscard]] static TArray<FPlayChange> GetDifferent(class MEditor& Editor);

    /** Sets the noted values in the scene, as one undo step */
    static TResult<struct FCommandResult> Keep(class MEditor& Editor);

    /** Asks with a notice whether to keep the values, when there are any */
    static void Offer(class MEditor& Editor);

    /** The noted values, held by their tool */
    [[nodiscard]] static FPlayChangesData& GetData(const class MEditor& Editor);
};
