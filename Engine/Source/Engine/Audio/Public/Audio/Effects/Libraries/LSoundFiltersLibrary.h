#pragma once

#include "Core/CoreMinimal.h"

// What sound effects are made of
class LSoundFiltersLibrary final
{
public: // Functions
    LSoundFiltersLibrary() = delete;

    /** For Smooth: how much of each new sample gets through, so that tones above Cutoff, in Hz, are lost */
    [[nodiscard]] static float GetShare(float Cutoff, float Rate)
    {
        return Cutoff >= MostCutoff ? 1.0f : 1.0f - LMathLibrary::Exp(-2.0f * LMathLibrary::Pi * LMathLibrary::Max(Cutoff, 1.0f) / Rate);
    }

    /** Lets Share of the way from Kept to Sample through, and keeps where it is */
    static float Smooth(float Sample, float Share, float& Kept)
    {
        Kept += (Sample - Kept) * Share;
        return Kept;
    }

    /** What is left of a sound, from 1, after it rang for Seconds in a place where a sound is gone after Decay seconds */
    [[nodiscard]] static float GetRest(float Seconds, float Decay) { return LMathLibrary::Pow(0.001f, Seconds / LMathLibrary::Max(Decay, 0.01f)); }

public: // Variables
    /** From this tone on nothing is lost, in Hz: nobody hears higher ones */
    static constexpr float MostCutoff = 20000.0f;
};
