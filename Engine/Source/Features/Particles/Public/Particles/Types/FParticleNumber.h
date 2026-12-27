#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FCurve.h"

// Where a number of an effect comes from
enum class EParticleNumber : uint8
{
    Fixed,   // Always the same
    Between, // Another one each time, between two
    Curve,   // Follows a curve while the emitter runs, from 0 at its start to 1 at its end
    Value,   // A value of the effect, which a game can set
};

// A number of an effect: always the same, between two, from a curve, or set by a game
struct MSTRUCT(DisplayName("Number")) FParticleNumber final
{
public: // Functions
    /** 0 */
    FParticleNumber() = default;

    /** Always Number */
    FParticleNumber(float Number) : From(Number), To(Number) {}

    /** Another one each time, between InFrom and InTo */
    FParticleNumber(float InFrom, float InTo) : Kind(EParticleNumber::Between), From(InFrom), To(InTo) {}

    /** The number for something that starts now, with Random from 0 to 1 */
    [[nodiscard]] float Get(const struct FParticleMoment& Moment, float Random) const;

    /** Writes Count such numbers to Out, for things that start now */
    void Fill(const FParticleMoment& Moment, float* Out, int32 Count) const;

    [[nodiscard]] bool operator==(const FParticleNumber& Other) const = default;

public: // Variables
    /** Where it comes from */
    MPROPERTY(EditAnywhere, Tooltip("Always the same, between two, along a curve while the emitter runs, or a value that a game sets"))
    EParticleNumber Kind = EParticleNumber::Fixed;

    /** The number, or the smallest one */
    MPROPERTY(EditAnywhere, EditCondition("Kind == Fixed | Between | Value"), Tooltip("The number, or the smallest of the two"))
    float From = 0.0f;

    /** The largest one, with Between */
    MPROPERTY(EditAnywhere, EditCondition("Kind == Between"), Tooltip("The largest of the two"))
    float To = 0.0f;

    /** With Curve, the number from the start of the emitter, at 0, to its end, at 1 */
    MPROPERTY(EditAnywhere, EditCondition("Kind == Curve"), Tooltip("The number from the start of the emitter to its end"))
    FCurve Curve;

    /** With Value, the name of the value, and From is used while the effect has none of that name */
    MPROPERTY(EditAnywhere, EditCondition("Kind == Value"), Tooltip("The name of one of the effect's values"))
    FString Name;
};
