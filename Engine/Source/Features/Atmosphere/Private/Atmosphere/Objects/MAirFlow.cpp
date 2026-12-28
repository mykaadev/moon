#include "Atmosphere/Objects/MAirFlow.h"

#include "Atmosphere/Libraries/LAirObstaclesLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"

MAirFlow::MAirFlow(MJobSystem* InJobs)
    : Jobs(InJobs)
{
}

MAirFlow::~MAirFlow()
{
    if (Running.IsValid())
    {
        Jobs->Wait(Running);
    }
}

void MAirFlow::Update(const SPhysics3DSubsystem& Physics, const FRenderWind& Wind, const FVector& Eye, float DeltaTime)
{
    Since += DeltaTime;
    if (Since < StepTime)
    {
        return;
    }
    Finish();
    const float Passed = LMathLibrary::Min(Since, LongestStep);
    Since = Since < 2.0f * StepTime ? Since - StepTime : 0.0f;
    Follow(Eye - Wind.Origin);
    const bool bBegins = !Tiles.Seen.ContainsByPredicate([](uint64 Seen) { return Seen != FAirTiles::New; });
    if (LAirObstaclesLibrary::Find(Physics, Eye, Wind.Origin, Tiles, Grid, Jobs))
    {
        Grid.UseFaces();
    }
    if (Grid.IsAtRest())
    {
        Next.Reset();
        return;
    }
    StepWind = Wind;
    const auto Step = [this, bBegins, Passed](int32, int32, int32)
    {
        ENGINE_TRACE_SCOPE("Wind.MoveAir");
        for (int32 Index = 0; Index < (bBegins ? FirstSteps : 1); ++Index)
        {
            Grid.Step(StepWind, bBegins ? FirstStepTime : Passed);
        }
        Next = Grid.IsAtRest() ? TSharedPtr<const FWindGrid>() : Grid.MakeGrid();
    };
    if (Jobs != nullptr)
    {
        Running = Jobs->Start(1, 1, Step);
    }
    else
    {
        Step(0, 1, 0);
    }
}

void MAirFlow::Finish()
{
    if (Running.IsValid())
    {
        ENGINE_TRACE_SCOPE("Wind.WaitForAir");
        Jobs->WaitOwn(Running);
        Running = FJobHandle();
    }
    Shown[0] = Shown[1];
    Shown[1] = Next;
}

void MAirFlow::AddTo(FRenderWind& Wind) const
{
    Wind.Grids[0] = Shown[0];
    Wind.Grids[1] = Shown[1];
    Wind.GridShare = LMathLibrary::Clamp(Since / StepTime, 0.0f, 1.0f);
}

void MAirFlow::Follow(const FVector& Eye)
{
    static constexpr float TileSize = static_cast<float>(FAirTiles::Tile) * FWindGrid::CellSize;
    static constexpr float Half = 0.5f * static_cast<float>(FWindGrid::Across) * FWindGrid::CellSize;
    const bool bFirst = Tiles.Seen.IsEmpty();
    int32 Now[2] = {};
    int32 Moved[2] = {};
    const float At[2] = {Eye.X, Eye.Y};
    for (int32 Axis = 0; Axis < 2; ++Axis)
    {
        const float Middle = static_cast<float>(Grid.GetFirst(Axis)) * FWindGrid::CellSize + Half;
        const bool bFollows = bFirst || LMathLibrary::Abs(At[Axis] - Middle) > Slack;
        Now[Axis] = bFollows ? LMathLibrary::RoundToInt((At[Axis] - Half) / TileSize) * FAirTiles::Tile : Grid.GetFirst(Axis);
        Moved[Axis] = (Now[Axis] - Grid.GetFirst(Axis)) / FAirTiles::Tile;
    }
    if (bFirst || Moved[0] != 0 || Moved[1] != 0)
    {
        Grid.MoveTo(Now[0], Now[1]);
        LAirObstaclesLibrary::MoveTiles(Tiles, Moved[0], Moved[1]);
    }
}
