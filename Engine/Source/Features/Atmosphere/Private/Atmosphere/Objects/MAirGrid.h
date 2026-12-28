#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FWindGrid.h"

// The X, Y and Z of the air in one cell, with a 0 behind them, which the processor works on at once
using FAirCell = float __attribute__((ext_vector_type(4)));

// The air around the solid things near an eye, in the cells of an FWindGrid. It holds only what they change of the open wind: without
// any it stays at 0, and the gusts of the open wind blow through it as they are.
// Between two cells lies a face. The air goes through an open face, and never through a solid one
class MAirGrid final
{
public: // Functions
    /** Air that nothing changes, over flat ground at height 0 */
    MAirGrid();

    /** Moves the grid so that its first cell is FirstX, FirstY, counted from the world's first origin. What it has in common with the
     * place before stays; the rest is open, with still changes */
    void MoveTo(int32 FirstX, int32 FirstY);

    /** Forgets what the air does, but not what is solid */
    void Calm();

    /** Lets Seconds pass in Wind */
    void Step(const struct FRenderWind& Wind, float Seconds);

    /** The changes of now, for the renderer and for code */
    [[nodiscard]] TSharedPtr<const FWindGrid> MakeGrid() const;

    /** Opens or closes the face between Cell and the one before it along Axis: X, Y, then up. True when it was not so before. Several
     * threads may do it for different cells, and one calls UseFaces after them */
    bool SetFace(int32 Axis, int32 Cell, bool bOpen);

    /** Lets the next step take over the faces that were opened or closed */
    void UseFaces() { bNewFaces = true; }

    /** True when nothing is solid and the air has come to rest, so a step would do nothing */
    [[nodiscard]] bool IsAtRest() const
    {
        return bAtRest && !bNewFaces && SolidFaces[0].IsEmpty() && SolidFaces[1].IsEmpty() && SolidFaces[2].IsEmpty();
    }

    /** The first cell along X and Y */
    [[nodiscard]] int32 GetFirst(int32 Axis) const { return First[Axis]; }

    /** How high the ground is in each column, in centimeters above the world's first origin, row by row */
    [[nodiscard]] TArray<float>& GetGround() { return Ground; }

private: // Functions
    /** Finds the solid faces, and how many open ones each cell has */
    void TakeFaces();

    /** Works out how many floors the air needs, and calms it above them */
    void FindUsedFloors();

    /** Moves Values, which has as many floors as fit in it, by Columns and Rows, with Fill where nothing was */
    static void Shift(TArray<float>& Values, int32 MovedX, int32 MovedY, float Fill);

    /** Works out how the open wind blows in each cell */
    void FindOpenWind(const struct FRenderWind& Wind);

    /** Lets the air carry its own changes along for Seconds */
    void Carry(float Seconds);

    /** Stops the air at the solid faces */
    void Stop();

    /** Pushes the air so that as much goes into each cell as comes out of it */
    void Balance();

    /** One round over the cells of Color, 0 or 1, which lie between those of the other color as on a chess board */
    void BalanceColor(int32 Color);

private: // Variables
    /** The same numbers as in FWindGrid */
    static constexpr int32 Across = FWindGrid::Across;
    static constexpr int32 Columns = FWindGrid::Columns;
    static constexpr int32 Floors = FWindGrid::Floors;
    static constexpr int32 Cells = FWindGrid::Cells;

    /** In how many rounds the air finds its balance. Each step begins with the balance of the one before */
    static constexpr int32 Rounds = 8;

    /** After this many seconds, a third is left of what a solid thing changed once the air is past it */
    static constexpr float Lasts = 12.0f;

    /** After this many seconds, a third is left of a difference between a face and the middles of its two cells. The middles do not see
     * a face that is too much beside one that is too little, so without this such a pattern stays for ever */
    static constexpr float Evens = 1.0f;

    /** The first cell along X and Y, and the height of the ground in each column */
    int32 First[2] = {};
    TArray<float> Ground;

    /** By axis and face: what solid things change of the air that goes through it, and 1 for an open face, 0 for a solid one */
    TArray<float> Changes[3];
    TArray<float> Open[3];

    /** In how many floors the air moves: as many as what is solid reaches, and some more, for the air that goes over it */
    static constexpr int32 FloorsAbove = 6;
    int32 UsedFloors = Floors;

    /** By axis: the solid faces */
    TArray<int32> SolidFaces[3];

    /** By column, how the wind blows there; by cell, how the wind's sources move the air, empty when none reaches the grid */
    TArray<FAirCell> OpenWind;
    TArray<FAirCell> SourceWind;

    /** By cell: the changes in its middle, and how much carrying them along adds */
    TArray<FAirCell> Middles;
    TArray<FAirCell> Added;

    /** By color, then by cell of that color: the pressure, how much more goes out than comes in, 1 for each open face by axis, and the
     * share of a cell that has as many open faces */
    TArray<float> Pressure[2];
    TArray<float> Surplus[2];
    TArray<float> OpenHalf[3][2];
    TArray<float> Share[2];

    /** By row of cells: 1 when each cell of it has six open faces, which is quicker */
    TArray<uint8> OpenRows;

    /** By cell: the pressure of both colors together */
    TArray<float> Whole;

    /** True while nothing moves in it */
    bool bAtRest = true;

    /** True when faces opened, closed or moved since the last step */
    bool bNewFaces = false;
};
