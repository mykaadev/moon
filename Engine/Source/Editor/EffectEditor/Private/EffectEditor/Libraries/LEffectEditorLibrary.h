#pragma once

#include "EffectEditor/Types/FEffectEditorData.h"

// What the window of an effect does, apart from drawing it
class LEffectEditorLibrary final
{
public: // Functions
    LEffectEditorLibrary() = delete;

    /** Reads the file of the effect */
    static void Read(FEffectEditorData& Data, class IEditorContext& Editor);

    /** Writes the effect into its file, for undo */
    [[nodiscard]] static TResult<FString> Save(FEffectEditorData& Data, IEditorContext& Editor);

    /** Takes over changes and lets the preview go on; once a frame */
    static void Update(FEffectEditorData& Data, IEditorContext& Editor);

    /** Copies the effect of a module into the project, and opens the copy */
    [[nodiscard]] static TResult<FString> MakeCopy(const FEffectEditorData& Data, IEditorContext& Editor);

    /** Notes a change of the effect */
    static void MarkChanged(FEffectEditorData& Data);

    /** Plays the preview from its start */
    static void Restart(FEffectEditorData& Data);

    /** Shows the effect as it is Seconds after its start, and holds it there */
    static void GoTo(FEffectEditorData& Data, float Seconds);

    /** The chosen emitter, or null */
    [[nodiscard]] static FParticleEmitter* FindEmitter(FEffectEditorData& Data);

    /** True when particles of the effect hit what is in their scene, so that the preview needs a floor */
    [[nodiscard]] static bool NeedsFloor(const FEffect& Effect);

    /** True when the effect shows little or nothing while it stands still: a trail, or dust along a way */
    [[nodiscard]] static bool NeedsMove(const FEffect& Effect);

    /** How long the timeline is, in seconds: until the last emitter ends */
    [[nodiscard]] static float GetLength(const FEffect& Effect);

    /** Lets modules that wait for the emitter Before wait for After, its new name */
    static void RenameSource(FEffect& Effect, FStringView Before, FStringView After);

    /** Why the emitter Index does not show what a person expects, or empty: it waits for one that is not there, or has too many particles */
    [[nodiscard]] static FString FindProblem(const FEffect& Effect, int32 Index, int32 Count);

    /** The menu that adds an emitter: a simple one, or one of another effect */
    [[nodiscard]] static TArray<struct FMenuItem> BuildAddMenu(IEditorContext& Editor);

    /** The menu of the chosen emitter */
    [[nodiscard]] static TArray<FMenuItem> BuildEmitterMenu(FEffectEditorData& Data);

    /** The menu that adds a module of Group */
    [[nodiscard]] static TArray<FMenuItem> BuildModuleMenu(EParticleGroup Group);

    /** The menu that gives the chosen emitter another look */
    [[nodiscard]] static TArray<FMenuItem> BuildLookMenu(FEffectEditorData& Data);

    /** Does what Item says */
    static void RunAction(FEffectEditorData& Data, IEditorContext& Editor, const FMenuItem& Item);

    /** The entity that a scene gets when a person drops the effect Entry there */
    [[nodiscard]] static TOptional<struct FPlacedEntity> GetPlaced(IEditorContext& Editor, const struct FAssetEntry& Entry);

private:
    /** Makes the world of the preview */
    static void MakeScene(FEffectEditorData& Data, IEditorContext& Editor);

    /** How high the floor is at first: farther below what falls out of a wide box, such as rain */
    [[nodiscard]] static float FindFloor(const FEffect& Effect);

    /** Where the effect is in the preview at the time of Data */
    [[nodiscard]] static FTransform GetPlace(const FEffectEditorData& Data);

    /** Lets Seconds pass in the preview */
    static void Advance(FEffectEditorData& Data, float Seconds);

    /** Gives the preview the floor that the effect needs, or takes it away */
    static void PutFloor(FEffectEditorData& Data);

    /** Lets the view show where the particles go in the first seconds */
    static void Fit(FEffectEditorData& Data);

    /** Puts the emitter at From to To */
    static void MoveEmitter(FEffectEditorData& Data, int32 From, int32 To);
};
