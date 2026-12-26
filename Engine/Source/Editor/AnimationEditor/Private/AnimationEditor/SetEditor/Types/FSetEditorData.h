#pragma once

#include "Animation/AnimationSets/Types/FAnimationSet.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Timeline/Types/TimelineTypes.h"
#include "EditorFramework/Views/Objects/MPreviewScene.h"

// What of a set is chosen, and so has its fields beside the window
enum class ESetPart : uint8
{
    Sequence,
    Picture,
    Notify,
};

// A choice in the window of a set
struct FSetChoice final
{
    /** What is chosen */
    ESetPart Part = ESetPart::Sequence;

    /** The sequence that plays, by its name */
    FString Sequence;

    /** For a picture: its layer as pictures hold it, empty for the first one */
    FString Layer;

    /** The direction that shows */
    int32 Direction = 0;

    /** For a notify: its place in the list, or IndexNone */
    int32 Notify = IndexNone;
};

// A line of the list of sequences
struct FSetRow final
{
    /** The category that it heads, or the name of its sequence */
    FString Text;

    /** The sequence with all that it takes from the base; null for a category */
    const FAnimationSequence* Sequence = nullptr;

    /** False when only the base has it */
    bool bOwn = true;

    /** What is wrong with it; empty when all is well */
    FString Problem;
};

// The state of the window of an animation set. Its library writes it, and its views read it to draw
struct FSetEditorData final
{
    /** The file that is open */
    FAssetId Asset;

    /** Why the file cannot be read; empty when it can */
    FString Problem;

    /** The set as the file has it, with a change that is being made */
    FAnimationSet Set;

    /** The same with all that it takes from its base, made again when bStale */
    FAnimationSet Merged;

    /** True when Set changed after Merged was made */
    bool bStale = true;

    /** The count of the sets when Merged was made, which grows as files change */
    uint64 SeenForgets = 0;

    /** True when the file does not have the last change yet */
    bool bChanged = false;

    /** What is chosen */
    FSetChoice Choice;

    /** What is chosen from the next frame on. A field that is left stores its text in the old choice first */
    TOptional<FSetChoice> Next;

    /** The fields of a picture that the set does not have itself yet */
    FSequencePicture NewPicture;

    /** True while it plays */
    bool bPlaying = true;

    /** How fast it plays here, by its place among the buttons */
    int32 Speed = 1;

    /** Where it is in the round, in seconds */
    float Time = 0.0f;

    /** The editor's clock when Time last went on */
    double ClockBefore = 0.0;

    /** True while boxes show, also those that are not there at this time */
    bool bBoxes = true;

    /** True while the lines between the bones of a model show */
    bool bBones = false;

    /** The view of the model; null for a set of pictures */
    TUniquePtr<MPreviewScene> Scene;

    /** The box that the mouse drags: 0 for none, 1 for its middle and 2 for its size */
    int32 BoxHeld = 0;

    /** What the timeline keeps */
    FTimelineState Timeline;

    /** The categories that are folded in the list */
    TArray<FString> Folded;

    /** How wide the list is, in UI pixels */
    float ListWidth = 190.0f;

    /** Where the menu of the timeline was opened */
    FTimelineSpot MenuSpot;

    /** What the menu of the list or of the pictures is about */
    FSetChoice MenuChoice;
};
