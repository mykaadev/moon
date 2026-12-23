#include "Terrain/MTerrainSculpts.h"

#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Components/MComponentRegistry.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/FTerrainAssetTypes.h"
#include "Terrain/Library/FTerrainChunks.h"
#include "Terrain/Library/FTerrainSculpts.h"
#include "Terrain/Library/FTerrainSurface.h"
#include "World/MSession.h"

static constexpr FLogCategory LogTerrainSculpts = FLogCategory("Terrain");

void MTerrainSculpts::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeginFrame;
    Types.RegisterSubsystem<MTerrainSculpts>(MoveTemp(Type));
}

void MTerrainSculpts::Initialize(MSession& Session)
{
    Registry = Session.FindSubsystem<MAssetRegistry>();
    Loader = Session.FindSubsystem<MAssetLoader>();
    if (Loader != nullptr)
    {
        PaintImages = MakeUnique<MTerrainPaintImages>(*Loader);
    }
}

void MTerrainSculpts::OnFrame(float)
{
    if (Registry == nullptr)
    {
        return;
    }
    for (const FAssetId Id : Registry->GetChangedAssets())
    {
        FEntry* const Entry = Entries.Find(Id);
        if (Entry == nullptr || Entry->bMadeInCode)
        {
            continue;
        }

        // A file that holds what this program wrote is no news, even when the sculpt moved on since
        const TResult<FTerrainSculpt> File = Load(Id);
        if (File.IsOk() && Entry->Sculpt.IsValid() && FTerrainSculpts::GetKey(*File) == Entry->FileKey)
        {
            continue;
        }
        Read(Id, *Entry);
        ++Revision;
    }
}

TSharedPtr<const FTerrainSculpt> MTerrainSculpts::Find(FAssetId Id)
{
    if (!Id.IsValid())
    {
        return {};
    }
    if (const FEntry* const Known = Entries.Find(Id); Known != nullptr && (Known->Sculpt.IsValid() || Known->bFailed))
    {
        return Known->Sculpt;
    }
    FEntry& Entry = Entries.FindOrAdd(Id);
    Read(Id, Entry);
    return Entry.Sculpt;
}

void MTerrainSculpts::Change(FAssetId Id, FTerrainSculpt Sculpt)
{
    Entries.FindOrAdd(Id).Sculpt = MakeShared<const FTerrainSculpt>(MoveTemp(Sculpt));
    ++Revision;
}

TResult<void> MTerrainSculpts::Save(FAssetId Id)
{
    FEntry* const Entry = Entries.Find(Id);
    if (Entry == nullptr || !Entry->Sculpt.IsValid() || Registry == nullptr)
    {
        return MakeError("There is no terrain sculpt {} to save.", Id);
    }
    const TResult<FString> File = Registry->FindFile(Id, FTerrainAssetTypes::Sculpt);
    ENGINE_RETURN_IF_ERROR(File);
    const TArray<uint8> Bytes = FTerrainSculpts::ToBytes(*Entry->Sculpt);
    const FStringView Data(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num());
    ENGINE_RETURN_IF_ERROR(FAssetFile::SaveData(File.GetValue(), Data));
    Entry->FileKey = FTerrainSculpts::GetKey(*Entry->Sculpt);
    return {};
}

void MTerrainSculpts::Show(MEntity Terrain, const FTerrainGround& Ground)
{
    if (Ground.bModified)
    {
        FLog::Error(LogTerrainSculpts, "The ground of '{}' is not changed: it holds what modifiers did, which would then "
                                       "work twice. Start from what GetGround gives.",
            Terrain.GetName());
        return;
    }

    // The first time it gets an id of its own, so a painted sculpt never changes while a game plays
    const FAssetId Id = Terrain.GetComponent<FTerrainComponent>().Sculpt;
    const FEntry* const Known = Entries.Find(Id);
    const bool bOwn = Known != nullptr && Known->bMadeInCode;
    const FAssetId Shown = bOwn ? Id : FAssetId::New();
    FEntry& Entry = Entries.FindOrAdd(Shown);
    Entry.bMadeInCode = true;
    Entry.Sculpt = Ground.Sculpt.IsValid()
        ? Ground.Sculpt
        : MakeShared<const FTerrainSculpt>(FTerrainSculpt(Ground.Columns, Ground.Rows));
    ++Revision;
    if (!bOwn)
    {
        Terrain.EditComponent<FTerrainComponent>().Sculpt = Shown;
    }
}

TResult<FTerrainGround> MTerrainSculpts::GetGround(const FTerrainComponent& Terrain)
{
    FTerrainGround Ground;
    Ground.Size = Terrain.Size;
    Ground.HeightRange = Terrain.HeightRange;
    if (Terrain.Heights.IsValid())
    {
        if (Loader == nullptr)
        {
            return MakeError("The terrain has no asset loader.");
        }
        const TResult<TSharedPtr<const FGrayImage>> Heights = Loader->LoadHeightMap(Terrain.Heights);
        ENGINE_RETURN_IF_ERROR(Heights);
        Ground.Heights = Heights.GetValue();
    }
    const TSharedPtr<const FTerrainSculpt> Sculpt = Find(Terrain.Sculpt);
    if (Terrain.Sculpt.IsValid() && !Sculpt.IsValid())
    {
        return MakeError("Its sculpt cannot be read.");
    }
    if (Sculpt.IsValid() && Sculpt->HasGrid())
    {
        Ground.Sculpt = Sculpt;
    }

    // A flat terrain gets whole chunks
    const int32 Quads = FTerrainChunks::GetChunkQuads(Terrain.ChunkQuads);
    const int32 Chunks = FMath::Max(FTerrainChunks::GetChunkCount(Terrain.Resolution, Quads), 1);
    FTerrainSurface::SetGrid(Ground, Chunks * Quads + 1);
    if (!FTerrainSurface::IsValid(Ground))
    {
        return MakeError("It needs a height image of at least 2 by 2 pixels, and a Height Range whose Y is above its X.");
    }
    return Ground;
}

void MTerrainSculpts::Acquire(FAssetId Id)
{
    if (Id.IsValid())
    {
        ++Entries.FindOrAdd(Id).Users;
    }
}

void MTerrainSculpts::Release(FAssetId Id)
{
    FEntry* const Entry = Entries.Find(Id);
    if (Entry != nullptr && --Entry->Users <= 0 && Entry->bMadeInCode)
    {
        Entries.Remove(Id);
    }
}

TResult<FTerrainSculpt> MTerrainSculpts::Load(FAssetId Id) const
{
    if (Registry == nullptr)
    {
        return MakeError("There are no assets to read it from.");
    }
    const TResult<TArray<uint8>> Data = Registry->LoadData(Id, FTerrainAssetTypes::Sculpt);
    ENGINE_RETURN_IF_ERROR(Data);

    // A new file is empty: a sculpt that takes the terrain's own grid
    return Data->IsEmpty() ? TResult<FTerrainSculpt>(FTerrainSculpt()) : FTerrainSculpts::FromBytes(*Data);
}

void MTerrainSculpts::Read(FAssetId Id, FEntry& Entry) const
{
    TResult<FTerrainSculpt> File = Load(Id);
    if (File.IsError())
    {
        FLog::Error(LogTerrainSculpts, "A terrain sculpt cannot be read: {}", File.GetError().Message);
        Entry.Sculpt.Reset();
        Entry.bFailed = true;
        return;
    }
    Entry.bFailed = false;
    Entry.FileKey = FTerrainSculpts::GetKey(*File);
    Entry.Sculpt = MakeShared<const FTerrainSculpt>(File.StealValue());
}
