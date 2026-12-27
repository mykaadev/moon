#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Timeline/Types/TimelineTypes.h"
#include "EditorFramework/Views/Objects/MPreviewScene.h"
#include "Particles/Subsystems/SEffectsSubsystem.h"
#include "Particles/Types/FEffect.h"

// What a menu of the window does
enum class EEffectAction : uint8
{
    AddEmitter,       // Adds a small fountain of dots
    AddEmitterFrom,   // Adds a copy of an emitter of another effect: Value is the asset, a space and the number of the emitter
    DuplicateEmitter, // Copies the chosen emitter
    DeleteEmitter,    // Removes the chosen emitter
    SwitchEmitter,    // Leaves the chosen emitter out, or uses it again
    BringForward,     // Draws the chosen emitter over the next one
    SendBack,         // Draws the chosen emitter under the one before
    AddModule,        // Adds a module to the chosen emitter: Value is its type
    ChangeLook,       // Gives the chosen emitter another look: Value is its type
};

// The state of the window of an effect
struct FEffectEditorData final
{
    /** The asset and what its file holds, with the changes that are not saved yet */
    FAssetId Asset;
    FEffect Effect;

    /** Why the file cannot be read; empty when it can */
    FString Problem;

    /** True when the effect belongs to a module, so that only a copy of it can change */
    bool bReadOnly = false;

    /** True while the file does not have a change yet */
    bool bChanged = false;

    /** True until the preview plays the last change */
    bool bStale = true;

    /** The chosen emitter, or IndexNone */
    int32 Emitter = 0;

    /** The preview, the effects of its world, and the one that plays */
    TUniquePtr<MPreviewScene> Scene;
    SEffectsSubsystem* Effects = nullptr;
    FEffectPlay Play;

    /** True while the preview shows the effect as in a 2D scene */
    bool bFlat = false;

    /** How high the floor of the preview is, in centimeters, which only effects that hit things have */
    float Floor = -100.0f;

    /** True while the preview moves the effect in a circle, so that trails show */
    bool bMoves = false;

    /** True once the preview has its floor where this effect needs it, and moves an effect that needs that */
    bool bPrepared = false;

    /** True until the view fits the effect */
    bool bFits = true;

    /** Whether time goes on, how fast, and how long the effect has played, in seconds */
    bool bPlaying = true;
    int32 Speed = 1;
    float Time = 0.0f;

    /** How long ago an effect that plays once was over, in seconds */
    float Over = 0.0f;

    /** The clock of the program in the last frame, in seconds */
    double ClockBefore = 0.0;

    /** How long the particles took in the last frames, in milliseconds */
    float Cost = 0.0f;

    /** What the timeline keeps, and how long it is, in seconds: that stays while a bar is dragged */
    FTimelineState Timeline;
    float TimelineLength = 1.0f;
};
