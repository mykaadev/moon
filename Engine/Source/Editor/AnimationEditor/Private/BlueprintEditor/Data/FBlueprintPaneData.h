#pragma once

#include "Assets/FAssetId.h"
#include "Blueprints/Components/FBlueprintStateComponent.h"
#include "CoreMinimal.h"
#include "Pictures/UI/SCharacter.h"
#include "World/MEntity.h"

// The state of the panel beside an animation blueprint. Its library writes it, and its view reads it to draw
struct FBlueprintPaneData final
{
    /** The blueprint that is open */
    FAssetId Asset;

    /** Where the blueprint is in the preview, whose values a person sets; without a program before the first graph */
    FBlueprintStateComponent Preview;

    /** The character of the running game that shows in place of the preview; not valid for none */
    MEntity Live;

    /** The direction that the preview shows */
    int32 Direction = 0;

    /** False while the preview holds */
    bool bPlaying = true;

    /** The time of the last frame, and what of it no step took yet, in seconds */
    double ClockBefore = 0.0;
    float Rest = 0.0f;

    /** The room that all sequences need, and the count of the sets when it was measured, which grows as files change */
    FCharacterRoom Room;
    uint64 MeasuredAt = 0;
    bool bMeasured = false;
};
