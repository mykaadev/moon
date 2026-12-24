#pragma once

#include "CoreMinimal.h"
#include "Menus/Data/FMenuItem.h"
#include "SetEditor/Data/FSetEditorData.h"

// What the menus of the window do
enum class ESetAction : uint8
{
    AddSequence,
    DuplicateSequence,
    DeleteSequence,
    MoveSequenceUp,
    MoveSequenceDown,
    ChangeHere,
    Mirror,
    ClearPicture,
    FillMirrored,
    OpenFlipbook,
    AddNotify,
    DuplicateNotify,
    DeleteNotify,
};

// Reads, changes and saves an animation set for its window
class FSetEditor final
{
public: // Functions
    FSetEditor() = delete;

    /** Reads the file again; what is chosen stays when it is still there */
    static void Read(FSetEditorData& Data, class MEditorContext& Editor);

    /** Writes the set into its file, for undo */
    [[nodiscard]] static TResult<FString> Save(FSetEditorData& Data, MEditorContext& Editor);

    /** Goes on by a frame: takes the next choice, fits the set to its base and plays */
    static void Update(FSetEditorData& Data, MEditorContext& Editor);

    /** The lines of the list: the sequences without a category, then each category with its own */
    [[nodiscard]] static TArray<FSetRow> GetRows(const FSetEditorData& Data, MEditorContext& Editor);

    /** What is wrong with Sequence; empty when all is well */
    [[nodiscard]] static FString FindProblem(const FSetEditorData& Data, MEditorContext& Editor, const FAnimationSequence& Sequence);

    /** The chosen sequence with all that it takes from the base, or null */
    [[nodiscard]] static const FAnimationSequence* FindShown(const FSetEditorData& Data);

    /** The chosen sequence as the file has it; null when only the base has it */
    [[nodiscard]] static FAnimationSequence* FindOwn(FSetEditorData& Data);

    /** The same, added first when only the base has it. With bNotifies it gets the notifies of the base too, as its own replace them */
    static FAnimationSequence* MakeOwn(FSetEditorData& Data, bool bNotifies);

    /** The picture that the file has for the chosen sequence at Layer and Direction, or null */
    [[nodiscard]] static FSequencePicture* FindOwnPicture(FSetEditorData& Data, FStringView Layer, int32 Direction);

    /** The chosen notify as the file has it, or null */
    [[nodiscard]] static FSequenceNotify* FindOwnNotify(FSetEditorData& Data);

    /** The names of the layers as pictures hold them, the first at the back: one empty name for a set without layers */
    [[nodiscard]] static TArray<FString> GetLayerKeys(const FAnimationSet& Set);

    /** Adds a sequence named after Name, or with a number after it, and chooses it. With a valid Flipbook it shows that */
    static void AddSequence(FSetEditorData& Data, FStringView Name, FAssetId Flipbook = {});

    /** Adds the sequences that the dragged asset Payload makes; false when it is not a flipbook */
    static bool AddDropped(FSetEditorData& Data, MEditorContext& Editor, FStringView Payload);

    /** Shows the flipbook Flipbook for Layer and Direction of the chosen sequence */
    static void SetFlipbook(FSetEditorData& Data, FStringView Layer, int32 Direction, FAssetId Flipbook);

    /** Puts a notify of the type Type, by its name in files, at Spot of the chosen sequence, and chooses it */
    static void AddNotify(FSetEditorData& Data, MEditorContext& Editor, FStringView Type, const FTimelineSpot& Spot);

    /** Moves the notify that Change names */
    static void MoveNotify(FSetEditorData& Data, const FTimelineChange& Change);

    /** Takes the chosen thing out: a notify, a picture or the sequence */
    static void DeleteChosen(FSetEditorData& Data);

    /** Makes a copy of the chosen notify or sequence, and chooses it */
    static void DuplicateChosen(FSetEditorData& Data);

    /** Gives pictures the new names of layers, after the list of them changed from Before */
    static void FollowLayers(FSetEditorData& Data, const TArray<FString>& Before);

    /** The menu of the sequence that Data.MenuChoice names; of the empty list without one */
    [[nodiscard]] static TArray<FMenuItem> BuildSequenceMenu(const FSetEditorData& Data);

    /** The menu of the picture that Data.MenuChoice names */
    [[nodiscard]] static TArray<FMenuItem> BuildPictureMenu(FSetEditorData& Data);

    /** The menu of a place on the timeline: what can be added there, and what the chosen notify can do */
    [[nodiscard]] static TArray<FMenuItem> BuildNotifyMenu(const FSetEditorData& Data);

    /** Does what the menu item Item says */
    static void RunAction(FSetEditorData& Data, MEditorContext& Editor, const FMenuItem& Item);

    /** How long a round of the chosen sequence takes, in seconds; never 0 */
    [[nodiscard]] static float GetLength(const FSetEditorData& Data, MEditorContext& Editor);

    /** How long a frame of the chosen sequence shows, in seconds */
    [[nodiscard]] static float GetStep(const FSetEditorData& Data, MEditorContext& Editor);

    /** Plays or stops; at the end of a sequence that does not loop it starts again */
    static void TogglePlay(FSetEditorData& Data, MEditorContext& Editor);

    /** Stops and goes By frames on */
    static void StepBy(FSetEditorData& Data, MEditorContext& Editor, int32 By);

    /** Stops at Time */
    static void GoTo(FSetEditorData& Data, float Time);

    /** Changes Sprite to what Layer of the chosen sequence shows for Direction at Share of the round; the picture, or null for nothing */
    static const FSequencePicture* ShowSprite(const FSetEditorData& Data, MEditorContext& Editor, FStringView Layer, int32 Direction, float Share, struct FSpriteComponent& Sprite);

    /** Notes that the set changed */
    static void MarkChanged(FSetEditorData& Data);

private: // Functions
    /** Where the sets and flipbooks of the editor's session are */
    [[nodiscard]] static class MAnimationSets& GetSets(MEditorContext& Editor);

    /** Name, or with the first free number after it, so that no sequence of the set has it yet */
    [[nodiscard]] static FString MakeName(const FSetEditorData& Data, FStringView Name);

    /** The first row of the timeline, from that of Notify down, where nothing of Sequence is at its time */
    [[nodiscard]] static int32 FindFreeTrack(const FAnimationSequence& Sequence, const FSequenceNotify& Notify);

    /** Shows the pictures of the directions that have none by mirroring those of the other side, for the layer Layer */
    static void FillMirrored(FSetEditorData& Data, FStringView Layer);

    /** Moves the chosen sequence By places in the file */
    static void MoveSequence(FSetEditorData& Data, int32 By);
};
