#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Types/FLightGrid.h"

// Sorts a view's lights into the cells of a light grid, so a point reads only the lights near it
class LLightGridsLibrary final
{
public: // Functions
    LLightGridsLibrary() = delete;

    /** The grid of a view that looks along Forward, over Lights placed relative to its eye */
    [[nodiscard]] static FLightGrid Build(TArrayView<const FDrawLight> Lights, const FMatrix44& ViewProjection,
        const FVector& Forward, bool bPerspective);

    /** The cell of Grid that holds the seen point Position, as the shaders find it; IndexNone before or past every light */
    [[nodiscard]] static int32 FindCell(const FLightGrid& Grid, const FVector& Position);

private: // Types
    // The planes between the cells: each faces the higher column or row
    struct FCellPlanes final
    {
        /** The planes between columns, from the left edge to the right one */
        TStaticArray<FPlane, FLightGrid::Columns + 1> Columns;

        /** The planes between rows, from the top edge to the bottom one */
        TStaticArray<FPlane, FLightGrid::Rows + 1> Rows;

        /** The planes between slices, from the nearest one to the farthest */
        TStaticArray<FPlane, FLightGrid::Slices + 1> Slices;
    };

    // A run of columns, rows or slices, from First to Last; none when Last is below First
    struct FSpan final
    {
        /** Its ends */
        int32 First = 0;
        int32 Last = -1;
    };

    // One light in one cell
    struct FEntry final
    {
        /** The cell, and the light's place among the view's lights */
        uint32 Cell = 0;
        uint32 Light = 0;
    };

private: // Functions
    /** Fits Grid's slices to the depths that Lights reach */
    static void FitSlices(FLightGrid& Grid, TArrayView<const FDrawLight> Lights);

    /** The slice at Depth, unbounded */
    [[nodiscard]] static float GetSlice(const FLightGrid& Grid, float Depth);

    /** The depth where slice Slice of Grid starts */
    [[nodiscard]] static float GetSliceStart(const FLightGrid& Grid, int32 Slice);

    /** The planes between the columns, the rows and the slices of Grid */
    [[nodiscard]] static FCellPlanes GetPlanes(const FLightGrid& Grid);

    /** The lowest and the highest signed distance from Plane that Light reaches, widened by Margin */
    [[nodiscard]] static FVector2 GetReach(const FDrawLight& Light, const FPlane& Plane, float Margin);

    /** What the light's reach is widened by, so rounding never leaves a cell out */
    [[nodiscard]] static float GetMargin(const FDrawLight& Light);

    /** The run of cells between Planes that Light may reach */
    [[nodiscard]] static FSpan GetSpan(const FDrawLight& Light, TArrayView<const FPlane> Planes);

    /** Adds the cells that light Index reaches to Entries, and counts it in them */
    static void AddLight(FLightGrid& Grid, const FCellPlanes& Planes, const FDrawLight& Light, int32 Index,
        TArray<FEntry>& Entries);

    /** Adds light Index to Cell, unless it is full */
    static void AddToCell(FLightGrid& Grid, int32 Cell, int32 Index, TArray<FEntry>& Entries);

    /** Moves Center onto the space between two Planes and shrinks the ball around it to the part there; false for none */
    [[nodiscard]] static bool ClipBall(const FPlane& Low, const FPlane& High, FVector& Center, float& Radius2);
};
