#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Jobs/Types/JobsTypes.h"

// The waveform of a sound asset, which a worker makes
struct FAssetWaveform final
{
    /** The job that reads the sound and fills Bars */
    FJobHandle Job;

    /** The loudness along the sound, each from 0 to 1; none for one that cannot be read. Only to be read once Job is done */
    TSharedPtr<TArray<float>> Bars;
};
