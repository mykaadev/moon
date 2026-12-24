#pragma once

#include "BlueprintEditor/Data/FBlueprintPaneData.h"
#include "CoreMinimal.h"
#include "Graphs/Data/FGraphPicture.h"
#include "Graphs/GraphKindTypes.h"

struct FAnimationBlueprint;
struct FAnimationSet;

// Runs an animation blueprint beside its graph as the game does, and finds what of it runs now
class FBlueprintPane final
{
public: // Functions
    FBlueprintPane() = delete;

    /** Takes Blueprint as it is now. The preview goes on where it was */
    static void Read(FBlueprintPaneData& Data, const FAnimationBlueprint& Blueprint);

    /** Finds the character of the running game that shows, and moves the preview on when there is none */
    static void Update(FBlueprintPaneData& Data, class MEditorContext& Editor);

    /** Starts the preview again, with the values that it has at first */
    static void Restart(FBlueprintPaneData& Data);

    /** Where the blueprint is that shows: on the character of the game, or in the preview. Null without a program */
    [[nodiscard]] static const FBlueprintStateComponent* FindState(const FBlueprintPaneData& Data);

    /** The set that plays; null when it has none that can be read */
    [[nodiscard]] static const FAnimationSet* FindSet(const FBlueprintPaneData& Data, MEditorContext& Editor);

    /** Gives the value at Place, counted from the first one of the blueprint, what Value has; a trigger that is on waits for an arrow */
    static void SetValue(FBlueprintPaneData& Data, int32 Place, const struct FNamedValue& Value);

    /** Makes it go to the state at State of the program */
    static void Go(FBlueprintPaneData& Data, int32 State);

    /** Lights the nodes, the states and the arrows of Picture that run now */
    static void Light(const FBlueprintPaneData& Data, FGraphPicture& Picture);

    /** The sequence Sequence as parts of the blueprint Graph that fit on Level, in the text that graph.paste takes: a state in a machine, or else a node that plays it */
    [[nodiscard]] static TResult<FString> MakeParts(const class MGraph& Graph, FStringView Sequence, FStringView Level);

    /** Finds what Graph, a blueprint, names that its set does not have */
    static void Check(MEditorContext& Editor, const MGraph& Graph, TArray<FGraphProblem>& Out);

    /** The sequences of the set of the blueprint that the field Row is a part of */
    [[nodiscard]] static TOptional<TArray<FString>> GetSequences(MEditorContext& Editor, const struct FPropertyRowView& Row);

    /** The names of the values of Kind in the blueprint that the field Row is a part of */
    [[nodiscard]] static TOptional<TArray<FString>> GetValues(const FPropertyRowView& Row, EValueKind Kind);

private: // Functions
    /** The same as FindState, to change */
    [[nodiscard]] static FBlueprintStateComponent* EditState(FBlueprintPaneData& Data);

    /** Moves the preview on by Seconds */
    static void Step(FBlueprintPaneData& Data, const FAnimationSet& Set, class MAnimationSets& Sets, float Seconds);
};
