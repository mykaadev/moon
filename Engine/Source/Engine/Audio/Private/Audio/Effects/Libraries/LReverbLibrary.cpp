#include "Audio/Effects/Libraries/LReverbLibrary.h"

#include "Audio/Effects/Libraries/LSoundFiltersLibrary.h"
#include "Audio/Effects/Types/FSoundEffect.h"

// How many delays feed each other, and how many blur what comes in
static constexpr int32 LineCount = 8;
static constexpr int32 BlurCount = 4;

// How long each is, in seconds: no two have a common part, so their echoes never fall together
static constexpr float LineSeconds[LineCount] = {0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0533f, 0.0617f, 0.0713f, 0.0839f};
static constexpr float BlurSeconds[BlurCount] = {0.0048f, 0.0036f, 0.0127f, 0.0093f};

// How much of a blur comes back into it
static constexpr float BlurShare = 0.6f;

// The memory begins with the filter of each line, then where each delay writes, then the samples of all
static constexpr int32 FirstPlace = LineCount;
static constexpr int32 FirstSample = FirstPlace + LineCount + BlurCount;

/** How many samples the delay Index holds, the lines first */
static int32 GetLength(int32 Index, float Rate)
{
    return static_cast<int32>((Index < LineCount ? LineSeconds[Index] : BlurSeconds[Index - LineCount]) * Rate) + 1;
}

int32 LReverbLibrary::GetMemorySize(float Rate)
{
    int32 Size = FirstSample;
    for (int32 Index = 0; Index < LineCount + BlurCount; ++Index)
    {
        Size += GetLength(Index, Rate);
    }
    return Size;
}

void LReverbLibrary::Add(const float* In, float Decay, float Brightness, float Amount, const FSoundBlock& Block, TArrayView<float> Memory)
{
    float* Samples[LineCount + BlurCount];
    int32 Lengths[LineCount + BlurCount];
    int32 Places[LineCount + BlurCount];
    float Rests[LineCount];
    float Shares[LineCount];
    float* Next = Memory.GetData() + FirstSample;
    for (int32 Index = 0; Index < LineCount + BlurCount; ++Index)
    {
        Samples[Index] = Next;
        Lengths[Index] = GetLength(Index, Block.Rate);
        Places[Index] = static_cast<int32>(Memory[FirstPlace + Index]);
        Next += Lengths[Index];
    }
    for (int32 Line = 0; Line < LineCount; ++Line)
    {
        // The filter of a line leaves of its highest tones what is left of them after the time that they ring
        const float Seconds = static_cast<float>(Lengths[Line]) / Block.Rate;
        Rests[Line] = LSoundFiltersLibrary::GetRest(Seconds, Decay);
        const float Left = LSoundFiltersLibrary::GetRest(Seconds, Decay * LMathLibrary::Clamp(Brightness, 0.05f, 1.0f)) / Rests[Line];
        Shares[Line] = 2.0f * Left / (1.0f + Left);
    }
    for (int32 Frame = 0; Frame < Block.Count; ++Frame)
    {
        float Sample = In[Frame];
        for (int32 Index = LineCount; Index < LineCount + BlurCount; ++Index)
        {
            float& Place = Samples[Index][Places[Index]];
            const float Old = Place;
            const float Fed = Sample - BlurShare * Old;
            Place = Fed;
            Sample = Old + BlurShare * Fed;
            Places[Index] = Places[Index] + 1 < Lengths[Index] ? Places[Index] + 1 : 0;
        }

        // Each line gets what comes out of all of them, and nothing is lost but by the rests
        float Out[LineCount];
        float Sum = 0.0f;
        for (int32 Line = 0; Line < LineCount; ++Line)
        {
            Out[Line] = LSoundFiltersLibrary::Smooth(Samples[Line][Places[Line]], Shares[Line], Memory[Line]) * Rests[Line];
            Sum += Out[Line];
        }
        const float Shared = Sum * (2.0f / static_cast<float>(LineCount));
        float Sides[2] = {0.0f, 0.0f};
        for (int32 Line = 0; Line < LineCount; ++Line)
        {
            Samples[Line][Places[Line]] = Out[Line] - Shared + Sample;
            Places[Line] = Places[Line] + 1 < Lengths[Line] ? Places[Line] + 1 : 0;
            Sides[Line & 1] += (Line & 2) != 0 ? -Out[Line] : Out[Line];
        }
        Block.Left[Frame] += Sides[0] * Amount;
        Block.Right[Frame] += Sides[1] * Amount;
    }
    for (int32 Index = 0; Index < LineCount + BlurCount; ++Index)
    {
        Memory[FirstPlace + Index] = static_cast<float>(Places[Index]);
    }
}
