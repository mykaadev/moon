#pragma once

#include "AnimationEditor/AnimationGraphEditor/Types/FAnimationGraphPaneData.h"
#include "Authoring/Graphs/Types/FGraphPicture.h"
#include "Core/CoreMinimal.h"
#include "World/Graphs/Types/GraphKindTypes.h"

struct FAnimationGraph;
struct FAnimationSet;

// Runs an animation graph in its window as the game does, and finds what of it runs now
class LAnimationGraphPaneLibrary final
{
public: // Functions
    LAnimationGraphPaneLibrary() = delete;

    /** Takes Graph as it is now. The preview goes on where it was */
    static void Read(FAnimationGraphPaneData& Data, const FAnimationGraph& Graph);

    /** Finds the character of the running game that shows, and moves the preview on when there is none */
    static void Update(FAnimationGraphPaneData& Data, class IEditorContext& Editor);

    /** Starts the preview again, with the values that it has at first */
    static void Restart(FAnimationGraphPaneData& Data);

    /** Where the graph is that shows: on the character of the game, or in the preview. Null without a program */
    [[nodiscard]] static const CAnimationGraphStateComponent* FindState(const FAnimationGraphPaneData& Data);

    /** The set that plays; null when it has none that can be read */
    [[nodiscard]] static const FAnimationSet* FindSet(const FAnimationGraphPaneData& Data, IEditorContext& Editor);

    /** Gives the value at Place, counted from the first one of the graph, what Value has; a trigger that is on waits for an arrow */
    static void SetValue(FAnimationGraphPaneData& Data, int32 Place, const struct FNamedValue& Value);

    /** Plays Sequence over the slot at Slot, as code can do in the game. An empty one ends what plays there */
    static void PlayOver(FAnimationGraphPaneData& Data, int32 Slot, FStringView Sequence);

    /** Makes it go to the state at State of the program */
    static void Go(FAnimationGraphPaneData& Data, int32 State);

    /** Lights the nodes, the states and the arrows of Picture that run now */
    static void Light(const FAnimationGraphPaneData& Data, FGraphPicture& Picture);

    /** The sequence Sequence as parts of Graph that fit on Level, in the text that graph.paste takes: a state in a machine, or else a node that plays it */
    [[nodiscard]] static TResult<FString> MakeParts(const class MGraph& Graph, FStringView Sequence, FStringView Level);

    /** Finds what Graph names that its set does not have */
    static void Check(IEditorContext& Editor, const MGraph& Graph, TArray<FGraphProblem>& Out);

    /** The sequences of the set of the graph that the field Row is a part of */
    [[nodiscard]] static TOptional<TArray<FString>> GetSequences(IEditorContext& Editor, const struct FPropertyRowView& Row);

    /** The layers of the set of the graph that the field Row is a part of */
    [[nodiscard]] static TOptional<TArray<FString>> GetLayers(IEditorContext& Editor, const FPropertyRowView& Row);

    /** The names of the state machines and slots in the graph that the field Row is a part of */
    [[nodiscard]] static TOptional<TArray<FString>> GetResults(const FPropertyRowView& Row);

    /** The bones and sockets of the model of the graph that the field Row is a part of */
    [[nodiscard]] static TOptional<TArray<FString>> GetBones(IEditorContext& Editor, const FPropertyRowView& Row);

    /** The names of the values of any of Kinds in the graph that the field Row is a part of */
    [[nodiscard]] static TOptional<TArray<FString>> GetValues(const FPropertyRowView& Row, TArrayView<const EValueKind> Kinds);

private: // Functions
    /** Makes the preview ready for the model of Set; false while that is read. A set of pictures is always ready */
    [[nodiscard]] static bool TakeModel(FAnimationGraphPaneData& Data, const FAnimationSet& Set, class SAnimationSetsSubsystem& Sets);

    /** Shows the model of Set in the pose of the character that shows; null for a set of pictures */
    static void PoseModel(FAnimationGraphPaneData& Data, IEditorContext& Editor, const FAnimationSet* Set);

    /** The same as FindState, to change */
    [[nodiscard]] static CAnimationGraphStateComponent* EditState(FAnimationGraphPaneData& Data);

    /** Moves the preview on by Seconds */
    static void Step(FAnimationGraphPaneData& Data, const FAnimationSet& Set, SAnimationSetsSubsystem& Sets, float Seconds);
};
