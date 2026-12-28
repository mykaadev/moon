#include "Atmosphere/Objects/MAirGrid.h"

#include "Rendering/Libraries/LWindFieldLibrary.h"
#include "Rendering/Types/RenderingTypes.h"

#include <cstring>

// How far each round of the balance goes beyond what the cells around ask for, which finds it in fewer rounds
static constexpr float Overshoot = 1.7f;

// Changes below this many centimeters per second everywhere count as none
static constexpr float Still = 1.0f;

// How far it is from a cell to the next one along each axis
static constexpr int32 Steps[3] = {1, FWindGrid::Across, FWindGrid::Columns};

MAirGrid::MAirGrid()
{
    Ground.SetNum(Columns, 0.0f);
    OpenWind.SetNum(Columns);
    Middles.SetNum(Cells);
    Added.SetNum(Cells);
    Whole.SetNum(Cells, 0.0f);
    OpenRows.SetNum(Cells / Across, 0);
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        Changes[Axis].SetNum(Cells, 0.0f);
        Open[Axis].SetNum(Cells, 1.0f);
        OpenHalf[Axis][0].SetNum(Cells / 2, 1.0f);
        OpenHalf[Axis][1].SetNum(Cells / 2, 1.0f);
    }
    for (int32 Color = 0; Color < 2; ++Color)
    {
        Pressure[Color].SetNum(Cells / 2, 0.0f);
        Surplus[Color].SetNum(Cells / 2, 0.0f);
        Share[Color].SetNum(Cells / 2, 0.0f);
    }
    TakeFaces();
}

void MAirGrid::MoveTo(int32 FirstX, int32 FirstY)
{
    const int32 MovedX = FirstX - First[0];
    const int32 MovedY = FirstY - First[1];
    if (MovedX == 0 && MovedY == 0)
    {
        return;
    }
    First[0] = FirstX;
    First[1] = FirstY;
    if (IsAtRest())
    {
        // All of it is open and still, wherever it is
        return;
    }
    Shift(Ground, MovedX, MovedY, 0.0f);
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        Shift(Changes[Axis], MovedX, MovedY, 0.0f);
        Shift(Open[Axis], MovedX, MovedY, 1.0f);
    }

    // No cell lies before those at the first sides, so their faces are open, also where one that came there was solid
    for (int32 Cell = 0; Cell < Cells; ++Cell)
    {
        Open[0][Cell] = Cell % Across == 0 ? 1.0f : Open[0][Cell];
        Open[1][Cell] = Cell / Across % Across == 0 ? 1.0f : Open[1][Cell];
    }
    for (int32 Color = 0; Color < 2; ++Color)
    {
        std::memset(Pressure[Color].GetData(), 0, sizeof(float) * Cells / 2);
    }
    UseFaces();
}

void MAirGrid::Shift(TArray<float>& Values, int32 MovedX, int32 MovedY, float Fill)
{
    TArray<float> Moved;
    Moved.SetNum(Values.Num(), Fill);
    const int32 Count = Across - LMathLibrary::Abs(MovedX);
    for (int32 Row = 0; Row < Values.Num() / Across && Count > 0; ++Row)
    {
        const int32 InFloor = Row % Across + MovedY;
        if (InFloor >= 0 && InFloor < Across)
        {
            std::memcpy(Moved.GetData() + Row * Across + LMathLibrary::Max(-MovedX, 0),
                Values.GetData() + (Row + MovedY) * Across + LMathLibrary::Max(MovedX, 0), sizeof(float) * static_cast<size_t>(Count));
        }
    }
    Values = MoveTemp(Moved);
}

void MAirGrid::Calm()
{
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        std::memset(Changes[Axis].GetData(), 0, sizeof(float) * Cells);
    }
    for (int32 Color = 0; Color < 2; ++Color)
    {
        std::memset(Pressure[Color].GetData(), 0, sizeof(float) * Cells / 2);
    }
    bAtRest = true;
}

bool MAirGrid::SetFace(int32 Axis, int32 Cell, bool bOpen)
{
    const float Now = bOpen ? 1.0f : 0.0f;
    const bool bChanged = Open[Axis][Cell] != Now;
    Open[Axis][Cell] = Now;
    return bChanged;
}

void MAirGrid::TakeFaces()
{
    bNewFaces = false;
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        SolidFaces[Axis].Clear();
        for (int32 Cell = 0; Cell < Cells; ++Cell)
        {
            // No air comes out of the ground, whatever the open wind does there
            const bool bGround = Axis == 2 && Cell < Columns;
            const float IsOpen = bGround ? 0.0f : Open[Axis][Cell];
            const int32 Color = (Cell + Cell / Across + Cell / Columns) & 1;
            OpenHalf[Axis][Color][Cell / 2] = IsOpen;
            if (IsOpen == 0.0f && !bGround)
            {
                SolidFaces[Axis].Add(Cell);
            }
        }
    }

    FindUsedFloors();

    // The cells at the sides and at the top meet the open wind, so nothing presses there
    for (int32 Floor = 0; Floor < Floors - 1; ++Floor)
    {
        for (int32 Row = 1; Row < Across - 1; ++Row)
        {
            const int32 Start = (Floor * Across + Row) * Across;
            bool bOpen = Floor > 0;
            for (int32 Cell = Start + 1; Cell < Start + Across - 1; ++Cell)
            {
                float Count = 0.0f;
                for (int32 Axis = 0; Axis < 3; ++Axis)
                {
                    Count += (Axis == 2 && Floor == 0 ? 0.0f : Open[Axis][Cell]) + Open[Axis][Cell + Steps[Axis]];
                }
                bOpen = bOpen && Count == 6.0f;
                Share[(Cell + Row + Floor) & 1][Cell / 2] = Count > 0.0f ? 1.0f / Count : 0.0f;
            }
            OpenRows[Start / Across] = bOpen ? 1 : 0;
        }
    }
}

void MAirGrid::FindUsedFloors()
{
    int32 Highest = -1;
    for (const TArray<int32>& Faces : SolidFaces)
    {
        // They are in the order of their cells
        Highest = Faces.IsEmpty() ? Highest : LMathLibrary::Max(Highest, Faces[Faces.Num() - 1] / Columns);
    }
    if (Highest < 0)
    {
        return;
    }
    UsedFloors = LMathLibrary::Min(Highest + 1 + FloorsAbove, Floors);
    for (TArray<float>& Each : Changes)
    {
        std::memset(Each.GetData() + UsedFloors * Columns, 0, sizeof(float) * static_cast<size_t>((Floors - UsedFloors) * Columns));
    }
    for (TArray<float>& Each : Pressure)
    {
        const int32 Used = (UsedFloors - 1) * Columns / 2;
        std::memset(Each.GetData() + Used, 0, sizeof(float) * static_cast<size_t>(Floors * Columns / 2 - Used));
    }
}

void MAirGrid::Step(const FRenderWind& Wind, float Seconds)
{
    if (bNewFaces)
    {
        TakeFaces();
    }
    FindOpenWind(Wind);
    Carry(Seconds);
    Stop();
    Balance();
}

void MAirGrid::FindOpenWind(const FRenderWind& Wind)
{
    const auto GetPlace = [this, &Wind](int32 Column, float Floor)
    {
        const float X = static_cast<float>(First[0] + Column % Across) + 0.5f;
        const float Y = static_cast<float>(First[1] + Column / Across) + 0.5f;
        return FVector(X * FWindGrid::CellSize, Y * FWindGrid::CellSize, Ground[Column] + Floor * FWindGrid::CellSize) + Wind.Origin;
    };
    for (int32 Column = 0; Column < Columns; ++Column)
    {
        const FVector Place = GetPlace(Column, 0.0f);
        const float Speed = Wind.Speed > 0.0f ? LWindFieldLibrary::GetOpenSpeed(Wind, FVector2(Place.X, Place.Y)) : 0.0f;
        FAirCell Air = 0.0f;
        Air.x = Wind.Direction.X * Speed;
        Air.y = Wind.Direction.Y * Speed;
        OpenWind[Column] = Air;
    }

    // The sources reach a few cells only
    SourceWind.Clear();
    for (const FRenderWindSource& Source : Wind.Sources)
    {
        const FVector Middle = (Source.Place - Wind.Origin) / FWindGrid::CellSize;
        const float Reach = Source.Radius / FWindGrid::CellSize;
        const auto GetCell = [](float Value) { return static_cast<int32>(LMathLibrary::Clamp(Value, 0.0f, static_cast<float>(Across))); };
        const int32 LowX = GetCell(Middle.X - Reach - static_cast<float>(First[0]));
        const int32 LowY = GetCell(Middle.Y - Reach - static_cast<float>(First[1]));
        const int32 HighX = GetCell(Middle.X + Reach - static_cast<float>(First[0]) + 1.0f);
        const int32 HighY = GetCell(Middle.Y + Reach - static_cast<float>(First[1]) + 1.0f);
        if (LowX >= HighX || LowY >= HighY)
        {
            continue;
        }
        if (SourceWind.IsEmpty())
        {
            SourceWind.SetNum(Cells, FAirCell(0.0f));
        }
        for (int32 Cell = 0; Cell < UsedFloors * Columns; ++Cell)
        {
            const int32 Column = Cell % Columns;
            const int32 X = Column % Across;
            const int32 Y = Column / Across;
            if (X >= LowX && X < HighX && Y >= LowY && Y < HighY)
            {
                const FVector Place = GetPlace(Column, static_cast<float>(Cell / Columns) + 0.5f);
                const FVector Air = LWindFieldLibrary::GetSourceVelocity(Source, Place);
                FAirCell Moved = 0.0f;
                Moved.x = Air.X;
                Moved.y = Air.Y;
                Moved.z = Air.Z;
                SourceWind[Cell] += Moved;
            }
        }
    }
}

void MAirGrid::Carry(float Seconds)
{
    if (bAtRest)
    {
        return;
    }
    const float* const X = Changes[0].GetData();
    const float* const Y = Changes[1].GetData();
    const float* const Z = Changes[2].GetData();
    const int32 Used = UsedFloors * Columns;
    for (int32 Cell = 0; Cell < Used; ++Cell)
    {
        // Past the last cells it goes on as in them
        const int32 Row = Cell / Across;
        const int32 NextX = Cell % Across < Across - 1 ? Cell + 1 : Cell;
        const int32 NextY = Row % Across < Across - 1 ? Cell + Across : Cell;
        const int32 NextZ = Cell < Used - Columns ? Cell + Columns : Cell;
        FAirCell Middle = 0.0f;
        Middle.x = X[Cell] + X[NextX];
        Middle.y = Y[Cell] + Y[NextY];
        Middle.z = Z[Cell] + Z[NextZ];
        Middles[Cell] = Middle * 0.5f;
    }

    // What is in a cell now was where the air of the cell comes from
    using FWholeCell = int32 __attribute__((ext_vector_type(4)));
    const FAirCell* const From = Middles.GetData();
    const float Moved = Seconds / FWindGrid::CellSize;
    const float Kept = LMathLibrary::Exp(-Seconds / Lasts);
    FAirCell Last = 0.0f;
    Last.x = static_cast<float>(Across) - 1.001f;
    Last.y = static_cast<float>(Across) - 1.001f;
    Last.z = static_cast<float>(UsedFloors) - 1.001f;
    const bool bSources = !SourceWind.IsEmpty();
    for (int32 Cell = 0; Cell < Used; ++Cell)
    {
        const int32 Column = Cell % Columns;
        FAirCell Here = 0.0f;
        Here.x = static_cast<float>(Column % Across);
        Here.y = static_cast<float>(Column / Across);
        Here.z = static_cast<float>(Cell / Columns);
        const FAirCell Air = From[Cell] + OpenWind[Column] + (bSources ? SourceWind[Cell] : FAirCell(0.0f));
        const FAirCell Came = Here - Air * Moved;
        const FAirCell NotBelow = Came > 0.0f ? Came : FAirCell(0.0f);
        const FAirCell At = NotBelow < Last ? NotBelow : Last;
        const FWholeCell Low = __builtin_convertvector(At, FWholeCell);
        const FAirCell In = At - __builtin_convertvector(Low, FAirCell);
        const FAirCell* const Corner = From + Low.z * Columns + Low.y * Across + Low.x;
        const auto Blend = [](FAirCell A, FAirCell B, float Part) { return A + (B - A) * Part; };
        const FAirCell Below = Blend(Blend(Corner[0], Corner[1], In.x), Blend(Corner[Across], Corner[Across + 1], In.x), In.y);
        const FAirCell* const Over = Corner + Columns;
        const FAirCell Above = Blend(Blend(Over[0], Over[1], In.x), Blend(Over[Across], Over[Across + 1], In.x), In.y);
        Added[Cell] = Blend(Below, Above, In.z) * Kept - From[Cell];
    }

    // Each face takes the mean of what its two cells add, and comes a little closer to the mean of the cells themselves
    const float Closer = 1.0f - LMathLibrary::Exp(-Seconds / Evens);
    const FAirCell* const More = Added.GetData();
    float* const FaceX = Changes[0].GetData();
    float* const FaceY = Changes[1].GetData();
    float* const FaceZ = Changes[2].GetData();
    for (int32 Cell = 0; Cell < Used; ++Cell)
    {
        const int32 BeforeX = Cell % Across > 0 ? Cell - 1 : Cell;
        const int32 BeforeY = Cell / Across % Across > 0 ? Cell - Across : Cell;
        const int32 BeforeZ = Cell >= Columns ? Cell - Columns : Cell;
        FaceX[Cell] += 0.5f * (More[Cell].x + More[BeforeX].x) + Closer * (0.5f * (From[Cell].x + From[BeforeX].x) - FaceX[Cell]);
        FaceY[Cell] += 0.5f * (More[Cell].y + More[BeforeY].y) + Closer * (0.5f * (From[Cell].y + From[BeforeY].y) - FaceY[Cell]);
        FaceZ[Cell] += 0.5f * (More[Cell].z + More[BeforeZ].z) + Closer * (0.5f * (From[Cell].z + From[BeforeZ].z) - FaceZ[Cell]);
    }
}

void MAirGrid::Stop()
{
    // What solid things change there is all of the open wind
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        for (const int32 Cell : SolidFaces[Axis])
        {
            const int32 Before = Cell - Steps[Axis];
            FAirCell Air = OpenWind[Cell % Columns] + OpenWind[Before % Columns];
            if (!SourceWind.IsEmpty())
            {
                Air += SourceWind[Cell] + SourceWind[Before];
            }
            Changes[Axis][Cell] = -0.5f * Air[Axis];
        }
    }
    std::memset(Changes[2].GetData(), 0, sizeof(float) * Columns);
}

void MAirGrid::Balance()
{
    const float* const X = Changes[0].GetData();
    const float* const Y = Changes[1].GetData();
    const float* const Z = Changes[2].GetData();
    const int32 Used = UsedFloors * Columns;
    for (int32 Floor = 0; Floor < UsedFloors - 1; ++Floor)
    {
        for (int32 Row = 1; Row < Across - 1; ++Row)
        {
            for (int32 Color = 0; Color < 2; ++Color)
            {
                const int32 Start = (Floor * Across + Row) * Across;
                const int32 Odd = (Color ^ Row ^ Floor) & 1;
                float* const Out = Surplus[Color].GetData() + Start / 2;
                for (int32 Half = 1 - Odd; Half < Across / 2 - Odd; ++Half)
                {
                    const int32 Cell = Start + 2 * Half + Odd;
                    Out[Half] = X[Cell + 1] - X[Cell] + Y[Cell + Across] - Y[Cell] + Z[Cell + Columns] - Z[Cell];
                }
            }
        }
    }
    for (int32 Round = 0; Round < Rounds; ++Round)
    {
        BalanceColor(0);
        BalanceColor(1);
    }

    // The air goes from where the pressure is high to where it is low
    for (int32 Row = 0; Row < Used / Across; ++Row)
    {
        const int32 Odd = (Row ^ (Row / Across)) & 1;
        const float* const Even = Pressure[Odd].GetData() + Row * (Across / 2);
        const float* const Other = Pressure[1 - Odd].GetData() + Row * (Across / 2);
        float* const Out = Whole.GetData() + Row * Across;
        for (int32 Half = 0; Half < Across / 2; ++Half)
        {
            Out[2 * Half] = Even[Half];
            Out[2 * Half + 1] = Other[Half];
        }
    }
    float Most = 0.0f;
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        const int32 Before = Steps[Axis];
        const float* const Here = Whole.GetData();
        const float* const IsOpen = Open[Axis].GetData();
        float* const Changed = Changes[Axis].GetData();
        for (int32 Cell = Axis == 2 ? Columns : Before; Cell < Used; ++Cell)
        {
            Changed[Cell] -= IsOpen[Cell] * (Here[Cell] - Here[Cell - Before]);
        }
        for (int32 Cell = 0; Cell < Used; ++Cell)
        {
            Most = LMathLibrary::Max(Most, LMathLibrary::Abs(Changed[Cell]));
        }
    }
    const bool bSolid = !SolidFaces[0].IsEmpty() || !SolidFaces[1].IsEmpty() || !SolidFaces[2].IsEmpty();
    bAtRest = false;
    if (!bSolid && Most < Still)
    {
        Calm();
    }
}

void MAirGrid::BalanceColor(int32 Color)
{
    static constexpr int32 HalfRow = Across / 2;
    static constexpr int32 HalfFloor = Columns / 2;
    for (int32 Floor = 0; Floor < UsedFloors - 1; ++Floor)
    {
        for (int32 Row = 1; Row < Across - 1; ++Row)
        {
            // The cells of a color are every second one of a row, so those beside one are at its number in the other color, and one more
            // or less by whether the row starts with this color
            const int32 Start = (Floor * Across + Row) * HalfRow;
            const int32 Odd = (Color ^ Row ^ Floor) & 1;
            const int32 Begin = 1 - Odd;
            const int32 End = HalfRow - Odd;
            float* const __restrict Here = Pressure[Color].GetData() + Start;
            const float* const __restrict Other = Pressure[1 - Color].GetData() + Start;
            const float* const __restrict Out = Surplus[Color].GetData() + Start;
            if (OpenRows[Floor * Across + Row] != 0)
            {
                for (int32 Half = Begin; Half < End; ++Half)
                {
                    const float Around = Other[Half + Odd - 1] + Other[Half + Odd] + Other[Half - HalfRow] + Other[Half + HalfRow]
                        + Other[Half - HalfFloor] + Other[Half + HalfFloor];
                    Here[Half] += Overshoot * ((Around - Out[Half]) * (1.0f / 6.0f) - Here[Half]);
                }
                continue;
            }

            // Only what lies behind an open face presses
            const float* const Low[3] = {OpenHalf[0][Color].GetData() + Start, OpenHalf[1][Color].GetData() + Start,
                OpenHalf[2][Color].GetData() + Start};
            const float* const High[3] = {OpenHalf[0][1 - Color].GetData() + Start + Odd, OpenHalf[1][1 - Color].GetData() + Start + HalfRow,
                OpenHalf[2][1 - Color].GetData() + Start + HalfFloor};
            const float* const Below = Floor > 0 ? Other - HalfFloor : Other;
            const float* const Part = Share[Color].GetData() + Start;
            for (int32 Half = Begin; Half < End; ++Half)
            {
                const float Around = Low[0][Half] * Other[Half + Odd - 1] + High[0][Half] * Other[Half + Odd]
                    + Low[1][Half] * Other[Half - HalfRow] + High[1][Half] * Other[Half + HalfRow]
                    + Low[2][Half] * Below[Half] + High[2][Half] * Other[Half + HalfFloor];
                const float Closed = Part[Half] > 0.0f ? Overshoot : 0.0f;
                Here[Half] += Closed * ((Around - Out[Half]) * Part[Half] - Here[Half]);
            }
        }
    }
}

TSharedPtr<const FWindGrid> MAirGrid::MakeGrid() const
{
    const TSharedPtr<FWindGrid> Grid = MakeShared<FWindGrid>();
    Grid->First[0] = First[0];
    Grid->First[1] = First[1];
    Grid->Ground = Ground;
    Grid->UsedFloors = UsedFloors;
    const int32 Used = UsedFloors * Columns;
    Grid->Changes.SetNum(Used);

    // The most that a face changes is the most that the middle of a cell can
    float Most = Still;
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        for (const float Change : Changes[Axis])
        {
            Most = LMathLibrary::Max(Most, LMathLibrary::Abs(Change));
        }
    }
    Grid->Most = Most;
    const float Scale = 0.5f * 32767.0f / Most;
    const float* const X = Changes[0].GetData();
    const float* const Y = Changes[1].GetData();
    const float* const Z = Changes[2].GetData();
    for (int32 Cell = 0; Cell < Used; ++Cell)
    {
        const int32 NextX = Cell % Across < Across - 1 ? Cell + 1 : Cell;
        const int32 NextY = Cell / Across % Across < Across - 1 ? Cell + Across : Cell;
        const int32 NextZ = Cell < Used - Columns ? Cell + Columns : Cell;
        FWindGrid::FChange& Change = Grid->Changes[Cell];
        Change.X = static_cast<int16>((X[Cell] + X[NextX]) * Scale);
        Change.Y = static_cast<int16>((Y[Cell] + Y[NextY]) * Scale);
        Change.Z = static_cast<int16>((Z[Cell] + Z[NextZ]) * Scale);
    }
    return Grid;
}
