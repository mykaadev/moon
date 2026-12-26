#pragma once

#include "Core/CoreMinimal.h"

// What a wind does at a place, just as the shaders have it in Wind.slang
class LWindFieldLibrary final
{
public: // Functions
    /** How fast the air moves at Place, and which way, in centimeters per second */
    [[nodiscard]] static FVector GetVelocity(const struct FRenderWind& Wind, const FVector& Place);

    /** The air that Source moves at Place, in centimeters per second */
    [[nodiscard]] static FVector GetSourceVelocity(const struct FRenderWindSource& Source, const FVector& Place);

    /** How far Wind moves what sways as Sway says at most, for a point Distance centimeters from where it is held */
    [[nodiscard]] static float GetReach(const struct FRenderWind& Wind, const struct FWindSway& Sway, float Distance);

    /** The same for a wind of the usual speed when nothing holds the bend back: times GetMostStrength, it is at least GetReach */
    [[nodiscard]] static float GetFreeReach(const struct FWindSway& Sway, float Distance);

    /** The most that Wind is stronger than the usual one */
    [[nodiscard]] static float GetMostStrength(const struct FRenderWind& Wind);

    /** How fast such a point moves at most, in centimeters per second */
    [[nodiscard]] static float GetFastest(const struct FRenderWind& Wind, const struct FWindSway& Sway, float Distance);

    /** How far such a point moves in any wind at all */
    [[nodiscard]] static float GetFarthest(const struct FWindSway& Sway, float Distance);

public: // Variables
    /** The speed that the values of a material are given for, in centimeters per second */
    static constexpr float UsualSpeed = 500.0f;

    /** A wind of this many times the usual one reaches at least as far as what pushes a plant aside */
    static constexpr float PushStrength = 6.7f;

private: // Functions
    /** A number from 0 to 1 for the cell of the ground in Column and Row */
    [[nodiscard]] static float GetCellNumber(int32 Column, int32 Row);

    /** Numbers from 0 to 1 that change smoothly over the ground */
    [[nodiscard]] static float GetGroundNoise(FVector2 Place);

    /** How far a point Distance from where it is held moves for each radian that it bends, at the most */
    [[nodiscard]] static float GetArm(const struct FWindSway& Sway, float Distance);

    /** How far such a point would bend in the usual wind if nothing held it back, in radians */
    [[nodiscard]] static float GetFreeBend(const struct FWindSway& Sway, float Distance);

    /** How far such a point bends, in radians, while the wind is Force times the usual one */
    [[nodiscard]] static float GetBend(const struct FWindSway& Sway, float Force, float Distance);

private: // Variables
    /** The most that anything bends, in radians, and the most that the swings add up to */
    static constexpr float MostBend = 1.4f;
    static constexpr float MostSwing = 1.365f;

    /** What hangs swings out as far as something of this length bends, in centimeters */
    static constexpr float HangLength = 100.0f;
};
