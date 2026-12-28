#pragma once

#include "Core/CoreMinimal.h"

// What a wind does at a place, just as the shaders have it in Wind.slang
class LWindFieldLibrary final
{
public: // Functions
    /** How fast the air moves at Place, and which way, around what is solid too, in centimeters per second */
    [[nodiscard]] static FVector GetVelocity(const struct FRenderWind& Wind, const FVector& Place);

    /** The air that Source moves at Place, in centimeters per second */
    [[nodiscard]] static FVector GetSourceVelocity(const struct FRenderWindSource& Source, const FVector& Place);

    /** How fast the wind blows over Place on the ground, with its gust, when nothing stands in its way, in centimeters per second */
    [[nodiscard]] static float GetOpenSpeed(const struct FRenderWind& Wind, FVector2 Place);

    /** What the solid things of Grid change of the air at Place, measured from the world's first origin, in centimeters per second */
    [[nodiscard]] static FVector GetGridChange(const struct FWindGrid& Grid, const FVector& Place);

    /** How far any wind at all, or whatever walks by, moves what sways as Sway says, for a point Distance centimeters from
     * where it is held */
    [[nodiscard]] static float GetFarthest(const struct FWindSway& Sway, float Distance);

public: // Variables
    /** The speed that the values of a material are given for, in centimeters per second */
    static constexpr float UsualSpeed = 500.0f;

private: // Functions
    /** A number from 0 to 1 for the cell of the ground in Column and Row */
    [[nodiscard]] static float GetCellNumber(int32 Column, int32 Row);

    /** Numbers from 0 to 1 that change smoothly over the ground */
    [[nodiscard]] static float GetGroundNoise(FVector2 Place);

private: // Variables
    /** The most that the wind bends anything, and the most that something is pushed over, in radians */
    static constexpr float MostBend = 1.4f;
    static constexpr float MostPushed = 2.4f;
};
