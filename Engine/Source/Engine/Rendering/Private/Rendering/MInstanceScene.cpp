#include "Rendering/MInstanceScene.h"

#include "Math/FMatrix44.h"
#include "Rendering/Library/FShadowCascades.h"
#include "Rendering/MMaterial.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/RenderingTypes.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

#include <cfloat>

MInstanceScene::MInstanceScene(uint64 InSerial) : Serial(InSerial)
{
}

MInstanceScene::FPrimitive MInstanceScene::MakePrimitive(const MStaticMesh& Mesh, int32 Part, const FRenderMesh& Instance)
{
    const FTransform& Transform = Instance.Transform;
    // The matrix holds the place relative to the world's origin so precision stays near the eye
    const FMatrix44 World = FMatrix44::FromTransform(Transform);
    FPrimitive Primitive;
    for (int32 Row = 0; Row < 3; ++Row)
    {
        for (int32 Column = 0; Column < 4; ++Column)
        {
            Primitive.Rows[Row][Column] = World.M[Column][Row];
        }
    }

    // The sphere moves with the mesh and grows with its largest scale
    const bool bPart = Mesh.Parts.IsValidIndex(Part);
    const FVector BoundsMin = bPart ? Mesh.Parts[Part].BoundsMin : Mesh.BoundsMin;
    const FVector BoundsMax = bPart ? Mesh.Parts[Part].BoundsMax : Mesh.BoundsMax;
    const FVector Center = Transform.TransformPosition((BoundsMin + BoundsMax) * 0.5f);
    const float LargestScale = FMath::Max(
        FMath::Abs(Transform.Scale.X), FMath::Max(FMath::Abs(Transform.Scale.Y), FMath::Abs(Transform.Scale.Z)));
    Primitive.Sphere[0] = Center.X;
    Primitive.Sphere[1] = Center.Y;
    Primitive.Sphere[2] = Center.Z;
    Primitive.Sphere[3] = (BoundsMax - BoundsMin).Length() * 0.5f * LargestScale;
    const FLinearColor Multiply = FLinearColor::FromColor(Instance.Tint);
    Primitive.Tint[0] = Multiply.R;
    Primitive.Tint[1] = Multiply.G;
    Primitive.Tint[2] = Multiply.B;
    Primitive.EmissiveScale = Instance.EmissiveScale;
    Primitive.Id = Instance.Id;
    Primitive.Cell = static_cast<uint32>(FMath::Max(Instance.Cell, 0));

    // A rotation never mirrors, so only an odd number of negative scales does
    const bool bMirrored = Transform.Scale.X * Transform.Scale.Y * Transform.Scale.Z < 0.0f;
    Primitive.Flags = (Instance.bCastShadows ? FlagCastsShadows : 0u) | (Instance.bMoved ? FlagMoved : 0u)
        | (bMirrored ? FlagMirrored : 0u) | (Instance.bKeepRoundEdges ? FlagKeepsRoundEdges : 0u);
    return Primitive;
}

bool MInstanceScene::HasSamePlace(const FPrimitive& A, const FPrimitive& B)
{
    // Compared bit by bit, so a value sent again unchanged always counts as the same
    for (int32 Index = 0; Index < 12; ++Index)
    {
        if (FMath::BitCast<uint32>(A.Rows[Index / 4][Index % 4]) != FMath::BitCast<uint32>(B.Rows[Index / 4][Index % 4]))
        {
            return false;
        }
    }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        if (FMath::BitCast<uint32>(A.Sphere[Index]) != FMath::BitCast<uint32>(B.Sphere[Index]))
        {
            return false;
        }
    }
    return A.Cell == B.Cell && (A.Flags & FlagKeepsRoundEdges) == (B.Flags & FlagKeepsRoundEdges);
}

TArray<MInstanceScene::FMeshSection> MInstanceScene::MakeSections(
    const MStaticMesh& Mesh, int32 Part, const MMaterial* Material)
{
    TArray<FMeshSection> Sections;
    Sections.Reserve(Mesh.Sections.Num());
    const FVector Corner = Mesh.Parts.IsValidIndex(Part) ? Mesh.Parts[Part].BoundsMin : Mesh.GridStart;
    for (const MStaticMesh::FSection& Section : Mesh.Sections)
    {
        if (Section.Part != Part)
        {
            continue;
        }

        // The last level is kept however much error a view allows
        const bool bLast = Section.Lod + 1 >= Mesh.LodCount;
        FMeshSection Run;
        Run.Page = Mesh.Range->Page;
        Run.VertexOffset = static_cast<int32>(Mesh.Range->FirstVertex);
        Run.FirstIndex = Mesh.Range->FirstIndex + Section.FirstIndex;
        Run.IndexCount = Section.IndexCount;
        Run.State = static_cast<uint8>(
            (Section.bMasked && Material == nullptr ? StateMasked : 0) | (Section.bTwoSided ? StateTwoSided : 0));
        Run.Material = Material != nullptr ? Material->Range->FirstMaterial : Section.Material;
        Run.Lod = static_cast<uint32>(Section.Lod) | static_cast<uint32>(Mesh.LodCount) << 8;
        Run.LodError = Mesh.LodErrors.IsValidIndex(Section.Lod) ? Mesh.LodErrors[Section.Lod] : 0.0f;
        Run.NextLodError =
            bLast || !Mesh.LodErrors.IsValidIndex(Section.Lod + 1) ? FLT_MAX : Mesh.LodErrors[Section.Lod + 1];
        Run.Corner = Corner;

        // A single cluster is the whole run, which is culled as a mesh already
        if (Section.ClusterCount > 1)
        {
            Run.Clusters = Mesh.Range->Clusters + static_cast<uint64>(Section.FirstCluster) * sizeof(FGpuCluster);
            Run.ClusterCount = static_cast<uint32>(Section.ClusterCount);
            Run.ClusterFlags = (Section.bTwoSided ? 0u : ConeCamera) | (Section.bClosed ? ConeShadow : 0u);
            Run.MostShown = static_cast<uint32>(Section.MostShown);
            Run.Groups = Mesh.Range->ClusterGroups + static_cast<uint64>(Section.FirstGroup) * sizeof(FGpuClusterGroup);
            Run.GroupCount = static_cast<uint32>(Section.GroupCount);
            Run.Blocks = Mesh.Range->ClusterBlocks + static_cast<uint64>(Section.FirstBlock) * sizeof(FGpuClusterBlock);
            Run.DetailCenter = Section.DetailCenter;
            Run.DetailRadius = Section.DetailRadius;
        }
        if (Mesh.bClusterLevels)
        {
            Run.ClusterFlags |= Section.Lod == 0 ? HasLevels : Replaced;
        }
        Sections.Add(Run);
    }
    return Sections;
}

void MInstanceScene::Set(int32 Slot, const TSharedPtr<const MStaticMesh>& Mesh,
    const TSharedPtr<const MMaterial>& Material, TArrayView<const FMeshSection> InSections, const FPrimitive& Primitive)
{
    ENGINE_CHECKF(Slot >= 0, "An instance needs a slot.");
    AddPrimitives(Slot);

    // Sent again just where it was, showing the same cell, it changes no shadow
    const FPrimitive& Old = Primitives[Slot];
    const bool bPlaced = FirstSections[Slot] != IndexNone;
    const bool bSameSections = HasSameSections(Slot, InSections, Primitive.Flags);
    const bool bSamePlace = bPlaced && bSameSections && HasSamePlace(Old, Primitive);
    uint32 Moving = bPlaced ? Old.Flags & FlagMovingLately : 0u;
    if (!bSamePlace)
    {
        // A mesh placed elsewhere soon after its last move is moving
        if (bPlaced && Moving == 0 && ChangeSerial - MoveSerials[Slot] <= MovingWindow)
        {
            Moving = FlagMovingLately;
            MovingRecords.Add(Slot);
        }
        MoveSerials[Slot] = ChangeSerial;
        MarkCaster(Slot);
    }
    if (!bSameSections)
    {
        FreeSections(Slot);
        AddSections(Slot, InSections, Primitive.Flags);
    }
    Meshes[Slot] = Mesh;
    Materials[Slot] = Material;
    Primitives[Slot] = Primitive;
    Primitives[Slot].Flags |= Moving;
    MarkChanged(Slot, ChangedPrimitives, PrimitiveMarks);
    if (!bSamePlace)
    {
        MarkCaster(Slot);
    }
}

void MInstanceScene::AddSections(int32 Slot, TArrayView<const FMeshSection> InSections, uint32 Flags)
{
    const bool bCaster = (Flags & FlagCastsShadows) != 0;
    const uint8 Mirrored = (Flags & FlagMirrored) != 0 ? StateMirrored : 0;
    int32 Last = IndexNone;
    for (const FMeshSection& Section : InSections)
    {
        const int32 Batch = FindBatch(Section, static_cast<uint8>(Section.State | Mirrored));
        ++Batches[Batch].Count;
        const int32 Record = TakeSection();
        FSection& Placed = Sections[Record];
        Placed.Primitive = static_cast<uint32>(Slot);
        Placed.Batch = static_cast<uint32>(Batch);
        Placed.Material = Section.Material;
        Placed.Lod = Section.Lod;
        Placed.SeenClusters = TakeSeenWords(Section.ClusterCount);
        MarkChanged(Record, ChangedSections, SectionMarks);
        (Last == IndexNone ? FirstSections[Slot] : NextSections[Last]) = Record;
        Last = Record;
        ++SectionCount;
        CasterCount += bCaster ? 1 : 0;
    }
}

void MInstanceScene::Remove(int32 Slot)
{
    if (!Primitives.IsValidIndex(Slot) || (FirstSections[Slot] == IndexNone && !Meshes[Slot].IsValid()))
    {
        return;
    }
    MarkCaster(Slot);
    FreeSections(Slot);
    Meshes[Slot].Reset();
    Materials[Slot].Reset();
    Primitives[Slot] = {};
    MarkChanged(Slot, ChangedPrimitives, PrimitiveMarks);
}

void MInstanceScene::RemoveAll()
{
    for (int32 Slot = 0; Slot < Primitives.Num(); ++Slot)
    {
        Remove(Slot);
    }
}

void MInstanceScene::FinishChanges()
{
    for (const int32 Index : ChangedPrimitives)
    {
        PrimitiveMarks[Index] = 0;
    }
    for (const int32 Index : ChangedSections)
    {
        SectionMarks[Index] = 0;
    }
    ChangedPrimitives.Clear();
    ChangedSections.Clear();
    FinishedCasters = MoveTemp(ChangedCasters);
    ChangedCasters.Clear();
    ++ChangeSerial;

    // What stayed put for the whole window rejoins the still casters, drawn where it stopped
    MovingCasterCount = 0;
    int32 Kept = 0;
    for (const int32 Index : MovingRecords)
    {
        FPrimitive& Primitive = Primitives[Index];
        if ((Primitive.Flags & FlagMovingLately) == 0)
        {
            continue;
        }
        MovingCasterCount += (Primitive.Flags & FlagCastsShadows) != 0 ? 1 : 0;
        if (ChangeSerial - MoveSerials[Index] > MovingWindow)
        {
            Primitive.Flags &= ~FlagMovingLately;
            MarkChanged(Index, ChangedPrimitives, PrimitiveMarks);
            MarkCaster(Index);
            continue;
        }
        MovingRecords[Kept++] = Index;
    }
    MovingRecords.SetNum(Kept);
}

TArrayView<const int32> MInstanceScene::GetBatchOrder()
{
    if (bOrderChanged)
    {
        BatchOrder.Clear();
        for (int32 Number = 0; Number < Batches.Num(); ++Number)
        {
            if (Batches[Number].Count > 0)
            {
                BatchOrder.Add(Number);
            }
        }
        BatchOrder.Sort(
            [this](int32 Left, int32 Right)
            {
                const FBatch& A = Batches[Left];
                const FBatch& B = Batches[Right];
                if (A.Run.Page != B.Run.Page)
                {
                    return A.Run.Page < B.Run.Page;
                }
                if (A.Run.State != B.Run.State)
                {
                    return A.Run.State < B.Run.State;
                }
                return A.Run.FirstIndex < B.Run.FirstIndex;
            });
        bOrderChanged = false;
    }
    return BatchOrder;
}

void MInstanceScene::FreeSections(int32 Index)
{
    const bool bCaster = (Primitives[Index].Flags & FlagCastsShadows) != 0;
    for (int32 Record = FirstSections[Index]; Record != IndexNone;)
    {
        // A batch left without sections is free for another run
        FBatch& Batch = Batches[static_cast<int32>(Sections[Record].Batch)];
        FreeSeenWords(Sections[Record].SeenClusters, Batch.Run.ClusterCount);
        if (--Batch.Count == 0)
        {
            BatchNumbers.Remove(GetBatchKey(Batch.Run.Page, Batch.Run.FirstIndex, Batch.Run.State));
            FreeBatches.Add(static_cast<int32>(Sections[Record].Batch));
            bOrderChanged = true;
        }
        const int32 Next = NextSections[Record];
        Sections[Record] = {};
        NextSections[Record] = IndexNone;
        MarkChanged(Record, ChangedSections, SectionMarks);
        FreeSectionRecords.Add(Record);
        --SectionCount;
        CasterCount -= bCaster ? 1 : 0;
        Record = Next;
    }
    FirstSections[Index] = IndexNone;
}

bool MInstanceScene::HasSameSections(int32 Index, TArrayView<const FMeshSection> InSections, uint32 Flags) const
{
    static constexpr uint32 SectionFlags = FlagCastsShadows | FlagMirrored;
    if (FirstSections[Index] == IndexNone || (Primitives[Index].Flags & SectionFlags) != (Flags & SectionFlags))
    {
        return false;
    }
    const uint8 Mirrored = (Flags & FlagMirrored) != 0 ? StateMirrored : 0;
    int32 Record = FirstSections[Index];
    for (const FMeshSection& Section : InSections)
    {
        if (Record == IndexNone)
        {
            return false;
        }
        const FBatch& Batch = Batches[static_cast<int32>(Sections[Record].Batch)];
        const bool bSame = Batch.Run.Page == Section.Page && Batch.Run.FirstIndex == Section.FirstIndex
            && Batch.Run.State == (Section.State | Mirrored) && Batch.Run.Clusters == Section.Clusters && Sections[Record].Material == Section.Material
            && Sections[Record].Lod == Section.Lod;
        if (!bSame)
        {
            return false;
        }
        Record = NextSections[Record];
    }
    return Record == IndexNone;
}

void MInstanceScene::AddPrimitives(int32 Index)
{
    while (Primitives.Num() <= Index)
    {
        Primitives.Add({});
        Meshes.Add({});
        Materials.Add({});
        FirstSections.Add(IndexNone);
        PrimitiveMarks.Add(0);
        MoveSerials.Add(0);
    }
}

int32 MInstanceScene::TakeSection()
{
    if (!FreeSectionRecords.IsEmpty())
    {
        return FreeSectionRecords.Pop();
    }
    Sections.Add({});
    NextSections.Add(IndexNone);
    SectionMarks.Add(0);
    return Sections.Num() - 1;
}

uint32 MInstanceScene::TakeSeenWords(uint32 ClusterCount)
{
    const uint32 Words = (ClusterCount + 31) / 32;
    if (Words == 0)
    {
        return 0;
    }

    // The bits of the mesh that had a freed run may be left in it: the camera then tests a cluster it need not
    TArray<uint32>* const Free = FreeSeenRuns.Find(Words);
    if (Free != nullptr && !Free->IsEmpty())
    {
        return Free->Pop();
    }
    const uint32 First = static_cast<uint32>(SeenWordCount);
    SeenWordCount += static_cast<int32>(Words);
    return First;
}

void MInstanceScene::FreeSeenWords(uint32 First, uint32 ClusterCount)
{
    if (ClusterCount > 0)
    {
        FreeSeenRuns.FindOrAdd((ClusterCount + 31) / 32).Add(First);
    }
}

void MInstanceScene::MarkChanged(int32 Index, TArray<int32>& Changed, TArray<uint8>& Marks)
{
    if (Marks[Index] == 0)
    {
        Marks[Index] = 1;
        Changed.Add(Index);
    }
}

void MInstanceScene::MarkCaster(int32 Index)
{
    const FPrimitive& Primitive = Primitives[Index];
    if (FirstSections[Index] != IndexNone
        && (Primitive.Flags & (FlagCastsShadows | FlagMovingLately)) == FlagCastsShadows)
    {
        FSphere Caster;
        Caster.Center = FVector(Primitive.Sphere[0], Primitive.Sphere[1], Primitive.Sphere[2]);
        Caster.Radius = Primitive.Sphere[3];
        ChangedCasters.Add(Caster);
    }
}

int32 MInstanceScene::FindBatch(const FMeshSection& Section, uint8 State)
{
    const uint64 Key = GetBatchKey(Section.Page, Section.FirstIndex, State);
    if (const int32* Found = BatchNumbers.Find(Key))
    {
        return *Found;
    }
    int32 Number = IndexNone;
    if (!FreeBatches.IsEmpty())
    {
        Number = FreeBatches.Pop();
    }
    else
    {
        Batches.Add({});
        Number = Batches.Num() - 1;
    }
    FBatch& Batch = Batches[Number];
    Batch.Run = Section;
    Batch.Run.State = State;
    Batch.Count = 0;
    BatchNumbers.Add(Key, Number);
    bOrderChanged = true;
    return Number;
}

uint64 MInstanceScene::GetBatchKey(int32 Page, uint32 FirstIndex, uint8 State)
{
    // Three bits of state, then 32 of first index, then the page
    return (static_cast<uint64>(Page) << 35) | (static_cast<uint64>(FirstIndex) << 3) | State;
}

uint64 MInstanceScene::GetChangedRegions(
    const FKeptMap& Kept, const FShadowCascade& Cascade, const FVector& Eye, float LodTexels) const
{
    // The map heard every change when it was drawn for this scene and missed none
    const bool bHeard = Kept.Scene == Serial && Kept.Changes + 1 == ChangeSerial;
    if (!bHeard || Kept.LodTexels != LodTexels || !FShadowCascades::HasSameKey(Kept.Cascade, Cascade))
    {
        return ~0ull;
    }

    // A caster that came, went or changed is drawn again where it was and where it is
    const float MinRadius = FShadowCascades::GetMinCasterRadius(Cascade);
    uint64 Regions = 0;
    for (const FSphere& Sphere : FinishedCasters)
    {
        if (Sphere.Radius >= MinRadius)
        {
            Regions |= FShadowCascades::GetRegions(Cascade, Sphere.Center - Eye, Sphere.Radius);
        }
    }
    return Regions;
}
