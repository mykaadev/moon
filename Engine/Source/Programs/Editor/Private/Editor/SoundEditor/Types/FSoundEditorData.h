#pragma once

#include "Assets/Types/FAssetId.h"
#include "Audio/Types/AudioTypes.h"
#include "Core/CoreMinimal.h"

// The state of a sound's tab
struct FSoundEditorData final
{
    /** The sound */
    FAssetId Asset;

    /** The sound while it plays */
    FSoundHandle Hearing;

    /** Where the next Play starts, in seconds */
    float Start = 0.0f;

    /** True while it plays again and again */
    bool bLoop = false;

    /** The loudest sample of each column of the wave, made again when its width changes */
    TArray<float> Wave;
};
