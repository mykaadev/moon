#pragma once

#include "Core/Math/Types/FVector.h"

// Four numbers that the processor works on at once
using FFloat4 = float __attribute__((ext_vector_type(4)));
using FInt4 = int32 __attribute__((ext_vector_type(4)));

// Works on four numbers at once: the X, Y and Z of a vector with a 0 behind them, or the same number of four things
class LFoursLibrary final
{
public: // Functions
    LFoursLibrary() = delete;

    /** The four numbers together */
    [[nodiscard]] static FFloat4 Make(float X, float Y, float Z, float W)
    {
        FFloat4 Made;
        Made.x = X;
        Made.y = Y;
        Made.z = Z;
        Made.w = W;
        return Made;
    }

    /** The vector with a 0 behind it */
    [[nodiscard]] static FFloat4 From(const FVector& Vector) { return Make(Vector.X, Vector.Y, Vector.Z, 0.0f); }

    /** The first three numbers as a vector */
    [[nodiscard]] static FVector ToVector(FFloat4 Value) { return FVector(Value.x, Value.y, Value.z); }

    /** The dot product of two vectors */
    [[nodiscard]] static float Dot(FFloat4 A, FFloat4 B)
    {
        const FFloat4 Each = A * B;
        return Each.x + Each.y + Each.z;
    }

    /** The cross product of two vectors */
    [[nodiscard]] static FFloat4 Cross(FFloat4 A, FFloat4 B) { return A.yzxw * B.zxyw - A.zxyw * B.yzxw; }

    /** The larger of each pair of numbers */
    [[nodiscard]] static FFloat4 Max(FFloat4 A, FFloat4 B) { return A > B ? A : B; }

    /** The smaller of each pair of numbers */
    [[nodiscard]] static FFloat4 Min(FFloat4 A, FFloat4 B) { return A < B ? A : B; }

    /** The sine of each number of turns, with an error below 0.002 */
    [[nodiscard]] static FFloat4 SinTurns(FFloat4 Turns)
    {
        // Between half a turn back and half a turn on, then a parabola that is bent once more
        FFloat4 Left = Turns - __builtin_convertvector(__builtin_convertvector(Turns, FInt4), FFloat4);
        Left = Left > 0.5f ? Left - 1.0f : Left;
        Left = Left < -0.5f ? Left + 1.0f : Left;
        const FFloat4 Rough = Left * 8.0f - Left * __builtin_elementwise_abs(Left) * 16.0f;
        return Rough * 0.775f + Rough * __builtin_elementwise_abs(Rough) * 0.225f;
    }

    /** For each of four vectors, the sum of its first three numbers */
    [[nodiscard]] static FFloat4 AddUp(FFloat4 A, FFloat4 B, FFloat4 C, FFloat4 D)
    {
        const FFloat4 LowAB = __builtin_shufflevector(A, B, 0, 4, 1, 5);
        const FFloat4 LowCD = __builtin_shufflevector(C, D, 0, 4, 1, 5);
        const FFloat4 HighAB = __builtin_shufflevector(A, B, 2, 6, 3, 7);
        const FFloat4 HighCD = __builtin_shufflevector(C, D, 2, 6, 3, 7);
        return __builtin_shufflevector(LowAB, LowCD, 0, 1, 4, 5) + __builtin_shufflevector(LowAB, LowCD, 2, 3, 6, 7)
            + __builtin_shufflevector(HighAB, HighCD, 0, 1, 4, 5);
    }
};
