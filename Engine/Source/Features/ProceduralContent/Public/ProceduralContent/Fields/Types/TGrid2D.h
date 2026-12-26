#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Jobs/Objects/MJobSystem.h"

// Values on a square grid over the ground, such as heights, wetness or the index of a biome. Samples sit CellSize
// apart, the first at Origin, X along +X and Y along +Y. Make a field once and read it many times: drawing noise
// again for each question is far slower
template <typename ValueType>
class TGrid2D final
{
public: // Functions
    /** An empty grid */
    TGrid2D() = default;

    /** Width by Height samples, CellSize apart in centimeters, the first at Origin, each set to Fill */
    TGrid2D(int32 InWidth, int32 InHeight, float InCellSize = 100.0f, FVector2 InOrigin = FVector2::Zero(),
        const ValueType& Fill = ValueType())
        : Width(LMathLibrary::Max(InWidth, 0)), Height(LMathLibrary::Max(InHeight, 0)), CellSize(LMathLibrary::Max(InCellSize, 0.001f)),
          Origin(InOrigin)
    {
        Values.SetNum(Width * Height, Fill);
    }

    /** The number of samples along X */
    [[nodiscard]] int32 GetWidth() const { return Width; }

    /** The number of samples along Y */
    [[nodiscard]] int32 GetHeight() const { return Height; }

    /** The distance between two neighboring samples, in centimeters */
    [[nodiscard]] float GetCellSize() const { return CellSize; }

    /** Where the first sample is */
    [[nodiscard]] FVector2 GetOrigin() const { return Origin; }

    /** Where the last sample is */
    [[nodiscard]] FVector2 GetEnd() const
    {
        return Origin + FVector2(static_cast<float>(LMathLibrary::Max(Width - 1, 0)), static_cast<float>(LMathLibrary::Max(Height - 1, 0))) * CellSize;
    }

    /** True without samples */
    [[nodiscard]] bool IsEmpty() const { return Values.IsEmpty(); }

    /** True when (X, Y) is a sample of the grid */
    [[nodiscard]] bool IsInside(int32 X, int32 Y) const { return X >= 0 && Y >= 0 && X < Width && Y < Height; }

    /** The sample (X, Y), to read. Checks that it is inside */
    [[nodiscard]] const ValueType& Get(int32 X, int32 Y) const { return Values[ToIndex(X, Y)]; }

    /** The sample (X, Y), to change. Checks that it is inside */
    [[nodiscard]] ValueType& Edit(int32 X, int32 Y) { return Values[ToIndex(X, Y)]; }

    /** Sets the sample (X, Y) to Value. Checks that it is inside */
    void Set(int32 X, int32 Y, const ValueType& Value) { Values[ToIndex(X, Y)] = Value; }

    /** The sample nearest to (X, Y) that is inside the grid */
    [[nodiscard]] const ValueType& GetClamped(int32 X, int32 Y) const
    {
        return Get(LMathLibrary::Clamp(X, 0, Width - 1), LMathLibrary::Clamp(Y, 0, Height - 1));
    }

    /** Where the sample (X, Y) is, in centimeters */
    [[nodiscard]] FVector2 GetLocation(int32 X, int32 Y) const
    {
        return Origin + FVector2(static_cast<float>(X), static_cast<float>(Y)) * CellSize;
    }

    /** Location in samples from the first: whole numbers at samples, fractions between them */
    [[nodiscard]] FVector2 ToGrid(FVector2 Location) const { return (Location - Origin) / CellSize; }

    /** The sample nearest to Location, the edge's beyond the grid. Checks that the grid has samples */
    [[nodiscard]] const ValueType& SampleNearest(FVector2 Location) const
    {
        const FVector2 Grid = ToGrid(Location);
        return GetClamped(static_cast<int32>(LMathLibrary::Floor(Grid.X + 0.5f)), static_cast<int32>(LMathLibrary::Floor(Grid.Y + 0.5f)));
    }

    /** The four samples around Location blended by how near each is, the edge's beyond the grid. For numbers,
     * vectors and colors: types that add and multiply by a float */
    [[nodiscard]] ValueType Sample(FVector2 Location) const
    {
        const FVector2 Grid = ToGrid(Location);
        const float FloorX = LMathLibrary::Floor(Grid.X);
        const float FloorY = LMathLibrary::Floor(Grid.Y);
        const int32 X = static_cast<int32>(FloorX);
        const int32 Y = static_cast<int32>(FloorY);
        const float AlongX = LMathLibrary::Clamp(Grid.X - FloorX, 0.0f, 1.0f);
        const float AlongY = LMathLibrary::Clamp(Grid.Y - FloorY, 0.0f, 1.0f);
        const ValueType Near = GetClamped(X, Y) * (1.0f - AlongX) + GetClamped(X + 1, Y) * AlongX;
        const ValueType Far = GetClamped(X, Y + 1) * (1.0f - AlongX) + GetClamped(X + 1, Y + 1) * AlongX;
        return Near * (1.0f - AlongY) + Far * AlongY;
    }

    /** Sets each sample to Make(X, Y, Location), row by row */
    template <typename FunctionType>
    void Fill(FunctionType&& Make)
    {
        for (int32 Y = 0; Y < Height; ++Y)
        {
            for (int32 X = 0; X < Width; ++X)
            {
                Values[ToIndex(X, Y)] = Make(X, Y, GetLocation(X, Y));
            }
        }
    }

    /** Sets each sample to Make(X, Y, Location) on the worker threads of Jobs. Make must only read shared data */
    template <typename FunctionType>
    void Fill(MJobSystem& Jobs, FunctionType&& Make)
    {
        Jobs.ParallelFor(Height, 4, [this, &Make](int32 Begin, int32 End, int32 /*WorkerIndex*/)
        {
            for (int32 Y = Begin; Y < End; ++Y)
            {
                for (int32 X = 0; X < Width; ++X)
                {
                    Values[ToIndex(X, Y)] = Make(X, Y, GetLocation(X, Y));
                }
            }
        });
    }

    /** All samples, row after row from the first */
    [[nodiscard]] TArrayView<const ValueType> GetValues() const { return Values; }

private: // Functions
    /** The index of (X, Y) in Values */
    [[nodiscard]] int32 ToIndex(int32 X, int32 Y) const
    {
        ENGINE_CHECKF(IsInside(X, Y), "({}, {}) is outside a grid of {} by {}.", X, Y, Width, Height);
        return Y * Width + X;
    }

private: // Variables
    /** The number of samples along X */
    int32 Width = 0;

    /** The number of samples along Y */
    int32 Height = 0;

    /** The distance between two neighboring samples, in centimeters */
    float CellSize = 100.0f;

    /** Where the first sample is */
    FVector2 Origin;

    /** The samples, row after row */
    TArray<ValueType> Values;
};
