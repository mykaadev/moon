#pragma once

#include "Core/CoreMinimal.h"
#include "Particles/Types/FEffectRun.h"
#include "Particles/Types/FParticleLook.h"

// The bands along particles, such as trails: which particle goes on to which, and which way
class LParticleBandsLibrary final
{
public: // Functions
    LParticleBandsLibrary() = delete;

    /** Writes into Run.Shown how a band goes along its particles, one for each particle that they came from. The band goes on to where that
     * one is now, in From; those that came from none go on to Place while more appear */
    static void Link(FEmitterRun& Run, const FParticleBand& Band, const FEmitterRun* From, const FVector& Place);

private: // Types
    /** One band: its oldest and its newest particle, by their places in Run.Shown */
    struct FEnds final
    {
        /** The number of what they came from */
        uint32 Owner = 0;

        /** The places */
        int32 First = 0;
        int32 Last = 0;

        /** The band of the particle that came after its last one, or -1. Bands take turns, so it is most often the same one again */
        int32 Then = IndexNone;

        /** Where along it the texture starts, and how much of it one picture covers, in centimeters */
        float Start = 0.0f;
        float Whole = 1.0f;
    };

    /** How the particles in Run.Shown go on to each other */
    struct FLinks final
    {
        /** By place: that of the one before and of the next one, or -1 */
        TArray<int32> Previous;
        TArray<int32> Next;

        /** By place: its band, or -1 */
        TArray<int32> Band;

        /** How far along its band each is that Link added behind the particles, in centimeters */
        TArray<float> HeadLengths;
    };

private: // Functions
    /** Adds an end at Place to the band Bands[Band] */
    static void AddHead(FEmitterRun& Run, TArray<FEnds>& Bands, int32 Band, FLinks& Links, const FVector& Place);
};
