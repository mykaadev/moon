#pragma once

#include "Core/CoreMinimal.h"

// Numbers over the life of a particle, worked out beforehand, as many particles look them up
template <int32 Channels>
struct TParticleTable final
{
    /** How many steps a life has */
    static constexpr int32 Steps = 32;

    /** Takes what Work writes for each time from 0 to 1 */
    template <typename WorkType>
    explicit TParticleTable(const WorkType& Work)
    {
        for (int32 Step = 0; Step <= Steps; ++Step)
        {
            Work(static_cast<float>(Step) / static_cast<float>(Steps), Values[Step]);
        }
    }

    /** Multiplies the number at Index of each of Arrays by that of its channel at the time Times[Index], for Count of them */
    void MultiplyInto(const float* Times, float* const (&Arrays)[Channels], int32 Count) const
    {
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const float Place = LMathLibrary::Clamp(Times[Index], 0.0f, 1.0f) * static_cast<float>(Steps);
            const int32 Step = LMathLibrary::Min(static_cast<int32>(Place), Steps - 1);
            const float Share = Place - static_cast<float>(Step);
            const float* const From = Values[Step];
            const float* const To = Values[Step + 1];
            for (int32 Channel = 0; Channel < Channels; ++Channel)
            {
                Arrays[Channel][Index] *= From[Channel] + (To[Channel] - From[Channel]) * Share;
            }
        }
    }

    /** The numbers at each step */
    float Values[Steps + 1][Channels];
};
