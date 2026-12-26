// What walked through the plants around a view: a map of the ground, in cells that stay where they are in the world. What is
// pushed aside comes back slowly
module Pushes;

// How many cells the map has along each side, a power of two, and how large one is, in centimeters
public static const int PushCells = 128;
public static const float PushCellSize = 25.0;

// The map also has the most of each square of so many cells along each side, and so many squares, counted from its first cell
public static const int PushSquare = 8;
public static const int PushSquares = PushCells / PushSquare;

// What pushed a cell of the ground
public struct FPush
{
    // Which way, and how much: a length from 0 to 1
    public float2 Way;

    // How high its middle was above the world's first origin, and how far it reached, in centimeters
    public float Height;
    public float Radius;
};

// Where Cell is in the map: the map goes on at its other side, so nothing in it moves when the view does
public uint GetPushIndex(int2 Cell)
{
    const int2 In = Cell & (PushCells - 1);
    return uint(In.y * PushCells + In.x);
}

// The squares of the map Pushes, row by row: how much its cells are pushed at the most, and how much that changed
public float2* GetPushSquares(FPush* Pushes)
{
    return (float2*)(Pushes + PushCells * PushCells);
}

// True when a map that starts at First has Cell
public bool HoldsPush(int2 First, int2 Cell)
{
    return all(Cell >= First) && all(Cell < First + PushCells);
}
