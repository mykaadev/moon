#include "MeshPartition/Partition/Objects/MMeshPartition.h"

#include "Assets/Meshes/Libraries/LMeshClustersLibrary.h"
#include "Assets/Meshes/Libraries/LMeshDetailLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"
#include "Core/Profiling/Objects/MTraceScope.h"

MMeshPartition::MMeshPartition(MJobSystem* InJobs, MAssetLoader& InLoader, EPieceUse InUse)
    : Jobs(InJobs)
    , Loader(InLoader)
    , Use(InUse)
{
}

MMeshPartition::~MMeshPartition()
{
    // Only the meshes that are being made right now are waited for
    Wanted->Store(false);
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
    bSettled = false;
    BuildMesh = MakeShared<const FPieceBuild>(MoveTemp(Build));
}

void MMeshPartition::SetMaterials(TArray<FMeshMaterial> InMaterials, uint64 InKey)
{
    if (InKey != MaterialKey || !Materials.IsValid())
    {
        MaterialKey = InKey;
        Materials = MakeShared<const TArray<FMeshMaterial>>(MoveTemp(InMaterials));
    }
}

void MMeshPartition::SetViews(TArray<FDetailView> InViews)
{
    bSettled = bSettled && Views.IsEmpty() && InViews.IsEmpty();
    Views = MoveTemp(InViews);
}

TArray<int32> MMeshPartition::Update()
{
    if (bSettled)
    {
        return {};
    }
    Running.RemoveAll([](const FJobHandle& Job)
    {
        return MJobSystem::IsDone(Job);
    });
    TArray<int32> Changed;
    TArray<TSharedPtr<LBuildLibrary>> Waiting;
    for (int32 Index = 0; Index < Pieces.Num(); ++Index)
    {
        FPiece& Piece = Pieces[Index];
        const FAssetId Before = Piece.Shown;

        // A finished mesh shows even when its key is already old, so a surface that keeps changing keeps moving
        if (Piece.Build.IsValid() && Piece.Build->bDone.Load())
        {
            const TSharedPtr<LBuildLibrary> Build = MoveTemp(Piece.Build);
            Piece.Build.Reset();
            if (!Loader.FindMeshData(Build->Id).IsValid())
            {
                Loader.AddMeshData(Build->Id, MoveTemp(Build->Mesh), Build->Shape);
            }
            Show(Piece, Build->Id, Build->Key, Build->Level);
        }
        Measure(Piece);
        PickDetail(Piece);
        if (Piece.Shown != Piece.Wanted && !Piece.Build.IsValid())
        {
            if (Loader.FindMeshData(Piece.Wanted).IsValid())
            {
                Show(Piece, Piece.Wanted, Piece.Source.Key, Piece.Level);
                Measure(Piece);
                PickDetail(Piece);
            }
            else
            {
                Piece.Build = MakeBuild(Index);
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
        bSettled = Views.IsEmpty() && !IsBuilding();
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

TSharedPtr<MMeshPartition::LBuildLibrary> MMeshPartition::MakeBuild(int32 Index) const
{
    const FPiece& Piece = Pieces[Index];
    TSharedPtr<LBuildLibrary> Build = MakeShared<LBuildLibrary>();
    Build->Piece = Index;
    Build->Key = Piece.Source.Key;
    Build->Level = Piece.Level;
    Build->Id = Piece.Wanted;
    Build->Error = Piece.Errors.IsValidIndex(Piece.Level) ? Piece.Errors[Piece.Level] : 0.0f;

    Build->Materials = Materials;

    // Less detail and other materials are quickly taken from the mesh that shows
    if (Piece.Shown.IsValid() && Piece.ShownKey == Piece.Source.Key && Piece.ShownLevel <= Piece.Level)
    {
        Build->Source = Loader.FindMeshData(Piece.Shown);
        Build->Error = Piece.ShownLevel < Piece.Level ? Build->Error : 0.0f;
        Build->Shape = Build->Error == 0.0f ? Loader.GetShape(Piece.Shown) : 0;
    }
    return Build;
}

void MMeshPartition::Show(FPiece& Piece, FAssetId Id, uint64 Key, int32 Level)
{
    Piece.ShownKey = Key;
    Piece.ShownLevel = Level;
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
    Piece.Errors = LMeshClustersLibrary::GetLevelErrors(*Mesh);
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
        const float Allowed = LMeshDetailLibrary::GetAllowedError(Views, Piece.Center, Piece.Radius);
        Piece.Level = LMeshDetailLibrary::PickLevel(Piece.Errors, Allowed, Piece.Level);
    }
    const uint64 Kind = static_cast<uint64>(Piece.Level) * 2 + static_cast<uint64>(Use);
    Piece.Wanted = FAssetId::FromHash(HashCombine(HashCombine(Piece.Source.Key, MaterialKey), Kind));
}

void MMeshPartition::Start(TArray<TSharedPtr<LBuildLibrary>> Builds)
{
    const int32 Count = Builds.Num();
    for (const TSharedPtr<LBuildLibrary>& Build : Builds)
    {
        BuildCount += Build->Shape != 0 ? 0 : 1;
    }
    const FJobWork Work = [Builds = MoveTemp(Builds), Make = BuildMesh, Needed = Wanted, bCut = Use == EPieceUse::Draw](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End && Needed->Load(); ++Index)
        {
            ENGINE_TRACE_SCOPE("MeshPartition.Build");
            LBuildLibrary& Build = *Builds[Index];
            Build.Mesh = Build.Source.IsValid() ? *Build.Source : (*Make)(Build.Piece);
            if (Build.Materials.IsValid())
            {
                Build.Mesh.Materials = *Build.Materials;
            }
            if (bCut && Build.Mesh.Clusters.IsEmpty())
            {
                LMeshClustersLibrary::Cut(Build.Mesh, nullptr, true);
            }
            if (Build.Error > 0.0f)
            {
                LMeshClustersLibrary::Trim(Build.Mesh, Build.Error);
            }
            Build.Source.Reset();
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
