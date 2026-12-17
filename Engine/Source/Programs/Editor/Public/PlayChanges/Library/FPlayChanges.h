#pragma once

#include "CoreMinimal.h"
#include "PlayChanges/Data/FPlayChangesData.h"
#include "World/MEntity.h"

// Keeps the values that a person tunes while the game plays. Stop throws the play world away, so each value set by hand
// is noted when it is set; after Stop a notice offers to keep them, which sets them in the scene as one undo step. What
// the game itself changes is never noted
//
//     FPlayChanges::Note(Editor, Lamp, "Light.Intensity");   // after the value was set in the play world
class FPlayChanges final
{
public: // Functions
    FPlayChanges() = delete;

    /** Registers the command play.keep with Tool */
    static void RegisterCommands(class MEditorTool& Tool, class MEditor& Editor);

    /** Sees Play, which forgets the old values, and Stop, which offers the new ones; once a frame */
    static void Update(class MEditor& Editor);

    /** Notes that a person set the property Path of Entity; does nothing unless the game plays, or for an entity that
     *  the game made */
    static void Note(class MEditor& Editor, MEntity Entity, FStringView Path);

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
