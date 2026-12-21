#include "Partition/MMeshPartition.h"

#include "Assets/MAssetLoader.h"
#include "Jobs/MJobSystem.h"
#include "Meshes/Library/FMeshDetail.h"
#include "Profiling/Library/FTrace.h"
#include "Profiling/MTraceScope.h"

MMeshPartition::MMeshPartition(MJobSystem* InJobs, MAssetLoader& InLoader)
    : Jobs(InJobs)
    , Loader(InLoader)
{
}

MMeshPartition::~MMeshPartition()
{
    for (const FJobHandle& Job : Running)
    {
        Jobs->Wait(Job);
    }
    for (FPiece& Piece : Pieces)
    {
        Show(Piece, FAssetId());
    }
}

void MMeshPartition::SetPieces(const TArray<FMeshPiece>& InPieces, FPieceBuild Build)
{
    for (int32 Index = InPieces.Num(); Index < Pieces.Num(); ++Index)
    {
        Show(Pieces[Index], FAssetId());
    }
    const int32 Before = Pieces.Num();
    Pieces.SetNum(InPieces.Num());
    for (int32 Index = 0; Index < InPieces.Num(); ++Index)
    {
        // How far a new shape strays is not known yet, so its full mesh comes first
        FPiece& Piece = Pieces[Index];
        const FMeshPiece Source = InPieces[Index];
        if (Index >= Before || Piece.Source.Key != Source.Key)
        {
            Piece.Errors.Clear();
            Piece.Level = 0;
        }
        Piece.Center += Source.Origin - Piece.Source.Origin;
        Piece.Source = Source;
        PickDetail(Piece);
    }
    BuildMesh = MakeShared<const FPieceBuild>(MoveTemp(Build));
}

TArray<int32> MMeshPartition::Update()
{
    Running.RemoveAll([](const FJobHandle& Job)
    {
        return MJobSystem::IsDone(Job);
    });
    TArray<int32> Changed;
    TArray<TSharedPtr<FBuild>> Waiting;
    for (int32 Index = 0; Index < Pieces.Num(); ++Index)
    {
        FPiece& Piece = Pieces[Index];
        const FAssetId Before = Piece.Shown;

        // A finished mesh shows even when its key is already old, so a surface that keeps changing keeps moving
        if (Piece.Build.IsValid() && Piece.Build->bDone.Load())
        {
            const TSharedPtr<FBuild> Build = MoveTemp(Piece.Build);
            Piece.Build.Reset();
            if (!Loader.FindMeshData(Build->Id).IsValid())
            {
                Loader.AddMeshData(Build->Id, MoveTemp(Build->Mesh));
            }
            Show(Piece, Build->Id);
        }
        Measure(Piece);
        PickDetail(Piece);
        if (Piece.Shown != Piece.Wanted && !Piece.Build.IsValid())
        {
            if (Loader.FindMeshData(Piece.Wanted).IsValid())
            {
                Show(Piece, Piece.Wanted);
                Measure(Piece);
                PickDetail(Piece);
            }
            else
            {
                Piece.Build = MakeShared<FBuild>();
                Piece.Build->Piece = Index;
                Piece.Build->Level = Piece.Level;
                Piece.Build->Id = Piece.Wanted;
                Waiting.Add(Piece.Build);
            }
        }
        if (Piece.Shown != Before)
        {
            Changed.Add(Index);
        }
    }
    if (Waiting.IsEmpty())
    {
        return Changed;
    }
    ENGINE_TRACE_COUNTER("MeshPartition.Builds", Waiting.Num());
    Start(MoveTemp(Waiting));
    if (Jobs == nullptr)
    {
        // Built already, so this only shows them
        for (const int32 Index : Update())
        {
            Changed.AddUnique(Index);
        }
    }
    return Changed;
}

void MMeshPartition::Finish()
{
    while (IsBuilding())
    {
        for (const FJobHandle& Job : Running)
        {
            Jobs->WaitOwn(Job);
        }
        (void)Update();
    }
}

bool MMeshPartition::HasEveryMesh() const
{
    return !Pieces.ContainsByPredicate([](const FPiece& Piece)
    {
        return !Piece.Shown.IsValid();
    });
}

bool MMeshPartition::IsBuilding() const
{
    return Pieces.ContainsByPredicate([](const FPiece& Piece)
    {
        return Piece.Build.IsValid() || Piece.Shown != Piece.Wanted;
    });
}

void MMeshPartition::Show(FPiece& Piece, FAssetId Id)
{
    if (Piece.Shown == Id)
    {
        return;
    }
    if (Id.IsValid())
    {
        Loader.Acquire(Id);
    }
    if (Piece.Shown.IsValid())
    {
        Loader.Release(Piece.Shown);
    }
    Piece.Shown = Id;
}

void MMeshPartition::Measure(FPiece& Piece) const
{
    if (!Piece.Errors.IsEmpty() || Piece.Shown != Piece.Wanted)
    {
        return;
    }
    const TSharedPtr<const FMeshData> Mesh = Loader.FindMeshData(Piece.Shown);
    if (!Mesh.IsValid())
    {
        return;
    }
    Piece.Errors = Mesh->LodErrors;
    if (Piece.Errors.IsEmpty())
    {
        Piece.Errors.Add(0.0f);
    }
    const FVector Middle = (Mesh->BoundsMin + Mesh->BoundsMax) * 0.5f;
    Piece.Center = Piece.Source.Origin + Middle;
    Piece.Radius = (Mesh->BoundsMax - Middle).Length();
}

void MMeshPartition::PickDetail(FPiece& Piece) const
{
    if (Views.IsEmpty())
    {
        Piece.Level = 0;
    }
    else if (!Piece.Errors.IsEmpty())
    {
        const float Allowed = FMeshDetail::GetAllowedError(Views, Piece.Center, Piece.Radius);
        Piece.Level = FMeshDetail::PickLevel(Piece.Errors, Allowed, Piece.Level);
    }
    Piece.Wanted = FAssetId::FromHash(HashCombine(Piece.Source.Key, static_cast<uint64>(Piece.Level)));
}

void MMeshPartition::Start(TArray<TSharedPtr<FBuild>> Builds)
{
    const int32 Count = Builds.Num();
    BuildCount += Count;
    const FJobWork Work = [Builds = MoveTemp(Builds), Make = BuildMesh](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            ENGINE_TRACE_SCOPE("MeshPartition.Build");
            FBuild& Build = *Builds[Index];
            Build.Mesh = (*Make)(Build.Piece, Build.Level);
            Build.bDone.Store(true);
        }
    };
    if (Jobs != nullptr)
    {
        Running.Add(Jobs->Start(Count, 1, Work));
    }
    else
    {
        Work(0, Count, 0);
    }
}
