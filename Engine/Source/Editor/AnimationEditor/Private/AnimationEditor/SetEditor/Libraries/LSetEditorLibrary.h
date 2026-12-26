#pragma once

#include "AnimationEditor/SetEditor/Types/FSetEditorData.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Menus/Types/FMenuItem.h"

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
class LSetEditorLibrary final
{
public: // Functions
    LSetEditorLibrary() = delete;

    /** Reads the file again; what is chosen stays when it is still there */
    static void Read(FSetEditorData& Data, class IEditorContext& Editor);

    /** Writes the set into its file, for undo */
    [[nodiscard]] static TResult<FString> Save(FSetEditorData& Data, IEditorContext& Editor);

    /** Goes on by a frame: takes the next choice, fits the set to its base and plays */
    static void Update(FSetEditorData& Data, IEditorContext& Editor);

    /** The lines of the list: the sequences without a category, then each category with its own */
    [[nodiscard]] static TArray<FSetRow> GetRows(const FSetEditorData& Data, IEditorContext& Editor);

    /** True when the set has a model, whose clips the sequences play in place of flipbooks */
    [[nodiscard]] static bool IsModel(const FSetEditorData& Data) { return Data.Merged.Model.IsValid(); }

    /** The clips of the model that no sequence plays yet; empty while it is read */
    [[nodiscard]] static TArray<FString> FindFreeClips(const FSetEditorData& Data, IEditorContext& Editor);

    /** Adds a sequence for each of those clips */
    static void AddFreeClips(FSetEditorData& Data, IEditorContext& Editor);

    /** The clips that the sequence of the field Row can play */
    [[nodiscard]] static TOptional<TArray<FString>> GetClips(IEditorContext& Editor, const struct FPropertyRowView& Row);

    /** What is wrong with Sequence; empty when all is well */
    [[nodiscard]] static FString FindProblem(const FSetEditorData& Data, IEditorContext& Editor, const FAnimationSequence& Sequence);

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

    /** Adds a sequence named after Name, or with a number after it, and chooses it. With a valid Flipbook it shows that */
    static void AddSequence(FSetEditorData& Data, FStringView Name, FAssetId Flipbook = {});

    /** Adds the sequences that the dragged asset Payload makes; false when it is neither a flipbook nor a model with clips */
    static bool AddDropped(FSetEditorData& Data, IEditorContext& Editor, FStringView Payload);

    /** Shows the flipbook Flipbook for Layer and Direction of the chosen sequence */
    static void SetFlipbook(FSetEditorData& Data, FStringView Layer, int32 Direction, FAssetId Flipbook);

    /** Puts a notify of the type Type, by its name in files, at Spot of the chosen sequence, and chooses it */
    static void AddNotify(FSetEditorData& Data, IEditorContext& Editor, FStringView Type, const FTimelineSpot& Spot);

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
    static void RunAction(FSetEditorData& Data, IEditorContext& Editor, const FMenuItem& Item);

    /** How long a round of the chosen sequence takes, in seconds; never 0 */
    [[nodiscard]] static float GetLength(const FSetEditorData& Data, IEditorContext& Editor);

    /** How long a frame of the chosen sequence shows, in seconds */
    [[nodiscard]] static float GetStep(const FSetEditorData& Data, IEditorContext& Editor);

    /** Plays or stops; at the end of a sequence that does not loop it starts again */
    static void TogglePlay(FSetEditorData& Data, IEditorContext& Editor);

    /** Stops and goes By frames on */
    static void StepBy(FSetEditorData& Data, IEditorContext& Editor, int32 By);

    /** Stops at Time */
    static void GoTo(FSetEditorData& Data, float Time);

    /** Changes Sprite to what Layer of the chosen sequence shows for Direction at Share of the round; the picture, or null for nothing */
    static const FSequencePicture* ShowSprite(const FSetEditorData& Data, IEditorContext& Editor, FStringView Layer, int32 Direction, float Share, struct CSpriteComponent& Sprite);

    /** Notes that the set changed */
    static void MarkChanged(FSetEditorData& Data);

private: // Functions
    /** Where the sets and flipbooks of the editor's session are */
    [[nodiscard]] static class SAnimationSetsSubsystem& GetSets(IEditorContext& Editor);

    /** Name, or with the first free number after it, so that no sequence of the set has it yet */
    [[nodiscard]] static FString MakeName(const FSetEditorData& Data, FStringView Name);

    /** What is wrong with the clip of Sequence, for a set with a model; empty when all is well */
    [[nodiscard]] static FString FindClipProblem(const FSetEditorData& Data, IEditorContext& Editor, const FAnimationSequence& Sequence);

    /** Plays the chosen sequence on by Passed seconds */
    static void PlayOn(FSetEditorData& Data, IEditorContext& Editor, float Passed);

    /** Puts the model of the view into the pose of this moment */
    static void PoseModel(FSetEditorData& Data, IEditorContext& Editor);

    /** Adds the sequences of the clips of the model Id, which becomes that of the set when it has none */
    static bool AddModel(FSetEditorData& Data, IEditorContext& Editor, FAssetId Id);

    /** The first row of the timeline, from that of Notify down, where nothing of Sequence is at its time */
    [[nodiscard]] static int32 FindFreeTrack(const FAnimationSequence& Sequence, const FSequenceNotify& Notify);

    /** Shows the pictures of the directions that have none by mirroring those of the other side, for the layer Layer */
    static void FillMirrored(FSetEditorData& Data, FStringView Layer);

    /** Moves the chosen sequence By places in the file */
    static void MoveSequence(FSetEditorData& Data, int32 By);
};
