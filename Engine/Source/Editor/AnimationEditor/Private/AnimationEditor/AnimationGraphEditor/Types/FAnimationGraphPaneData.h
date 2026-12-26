#pragma once

#include "Animation/AnimationGraphs/Components/CAnimationGraphStateComponent.h"
#include "Animation/Animators/Components/CAnimatorStateComponent.h"
#include "AnimationEditor/Pictures/Widgets/WCharacterWidget.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Views/Objects/MPreviewScene.h"
#include "World/Types/FEntity.h"

// The state of the panel beside an animation graph. Its library writes it, and its view reads it to draw
struct FAnimationGraphPaneData final
{
    /** The graph that is open */
    FAssetId Asset;

    /** Where the graph is in the preview, whose values a person sets; without a program before the first graph */
    CAnimationGraphStateComponent Preview;

    /** The character of the running game that shows in place of the preview; not valid for none */
    FEntity Live;

    /** What the preview shows */
    CAnimatorStateComponent Shown;

    /** False while the preview holds */
    bool bPlaying = true;

    /** The time of the last frame, and what of it no step took yet, in seconds */
    double ClockBefore = 0.0;
    float Rest = 0.0f;

    /** The ids of what is chosen in the graph */
    TArray<FString> Chosen;

    /** The point of the blend space that the mouse moves, and where it is by now; IndexNone for none */
    int32 HeldPoint = IndexNone;
    FVector2 HeldAt;

    /** The view of the model; null for a set of pictures */
    TUniquePtr<MPreviewScene> Scene;

    /** The room that all sequences need, and the count of the sets when it was measured, which grows as files change */
    FCharacterRoom Room;
    uint64 MeasuredAt = 0;
    bool bMeasured = false;
};
