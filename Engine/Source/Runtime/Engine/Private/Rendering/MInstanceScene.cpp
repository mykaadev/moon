#include "Rendering/MInstanceScene.h"

#include "Math/FMatrix44.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/Vulkan/MVulkanDevice.h"

#include <cstring>

MInstanceScene::MInstanceScene()
    : Serial(NextSerial++)
{
}

MInstanceScene::FPrimitive MInstanceScene::MakePrimitive(const MStaticMesh& Mesh, const FTransform& Transform, FColor Tint, bool bCastShadows, float EmissiveScale, int32 Cell, bool bMoved, uint32 Id)
{
    // The matrix holds the place relative to the world's origin; the shaders take the eye away before they add the turned and scaled vertex, so precision stays near the eye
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
    const FVector Center = Transform.TransformPosition((Mesh.BoundsMin + Mesh.BoundsMax) * 0.5f);
    const float LargestScale = FMath::Max(FMath::Abs(Transform.Scale.X), FMath::Max(FMath::Abs(Transform.Scale.Y), FMath::Abs(Transform.Scale.Z)));
    const float Sphere[4] = {Center.X, Center.Y, Center.Z, (Mesh.BoundsMax - Mesh.BoundsMin).Length() * 0.5f * LargestScale};
    std::memcpy(Primitive.Sphere, Sphere, sizeof(Sphere));
    const FLinearColor Multiply = FLinearColor::FromColor(Tint);
    const float Tints[3] = {Multiply.R, Multiply.G, Multiply.B};
    std::memcpy(Primitive.Tint, Tints, sizeof(Tints));
    Primitive.EmissiveScale = EmissiveScale;
    Primitive.Id = Id;
    Primitive.Cell = static_cast<uint32>(FMath::Max(Cell, 0));

    // A rotation never mirrors, so only an odd number of negative scales does
    const bool bMirrored = Transform.Scale.X * Transform.Scale.Y * Transform.Scale.Z < 0.0f;
    Primitive.Flags = (bCastShadows ? FlagCastsShadows : 0u) | (bMoved ? FlagMoved : 0u) | (bMirrored ? FlagMirrored : 0u);
    return Primitive;
}

void MInstanceScene::GetSections(const MStaticMesh& Mesh, TArray<FMeshSection>& OutSections)
{
    OutSections.Reserve(Mesh.Sections.Num());
    for (const MStaticMesh::FSection& Section : Mesh.Sections)
    {
        const FBatch Batch{
            .Page = Mesh.Range->Page,
            .VertexOffset = static_cast<int32>(Mesh.Range->FirstVertex),
            .FirstIndex = Mesh.Range->FirstIndex + Section.FirstIndex,
            .IndexCount = Section.IndexCount,
            .State = static_cast<uint8>((Section.bMasked ? StateMasked : 0) | (Section.bTwoSided ? StateTwoSided : 0)),
            .Count = 0,
        };
        OutSections.Add({.Batch = Batch, .Material = Section.Material, .Lod = static_cast<uint32>(Section.Lod) | static_cast<uint32>(Mesh.LodCount) << 8});
    }
}

void MInstanceScene::Set(int32 Slot, const TSharedPtr<const MStaticMesh>& Mesh, TArrayView<const FMeshSection> InSections, const FPrimitive& Primitive)
{
    ENGINE_CHECKF(Slot >= 0, "An instance needs a slot.");
    while (SlotRecords.Num() <= Slot)
    {
        SlotRecords.Add(IndexNone);
    }
    if (SlotRecords[Slot] == IndexNone)
    {
        SlotRecords[Slot] = TakePrimitive();
    }
    Place(SlotRecords[Slot], Mesh, InSections, Primitive);
}

void MInstanceScene::Remove(int32 Slot)
{
    if (SlotRecords.IsValidIndex(Slot) && SlotRecords[Slot] != IndexNone)
    {
        Free(SlotRecords[Slot]);
        SlotRecords[Slot] = IndexNone;
    }
}

void MInstanceScene::AddTransient(const TSharedPtr<const MStaticMesh>& Mesh, TArrayView<const FMeshSection> InSections, const FPrimitive& Primitive)
{
    const int32 Index = TakePrimitive();
    Place(Index, Mesh, InSections, Primitive);
    Transients.Add(Index);
}

void MInstanceScene::RemoveTransients()
{
    for (const int32 Index : Transients)
    {
        Free(Index);
    }
    Transients.Clear();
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
        BatchOrder.Sort([this](int32 Left, int32 Right)
            {
            const FBatch& A = Batches[Left];
            const FBatch& B = Batches[Right];
            if (A.Page != B.Page)
            {
                return A.Page < B.Page;
            }
            if (A.State != B.State)
            {
                return A.State < B.State;
            }
            return A.FirstIndex < B.FirstIndex; });
        bOrderChanged = false;
    }
    return BatchOrder;
}

void MInstanceScene::Place(int32 Index, const TSharedPtr<const MStaticMesh>& Mesh, TArrayView<const FMeshSection> InSections, const FPrimitive& Primitive)
{
    // Where it was, then where it is, so a kept shadow map draws both again
    MarkCaster(Index);
    if (!HasSameSections(Index, InSections, Primitive.Flags))
    {
        FreeSections(Index);
        const bool bCaster = (Primitive.Flags & FlagCastsShadows) != 0;
        const uint8 Mirrored = (Primitive.Flags & FlagMirrored) != 0 ? StateMirrored : 0;
        int32 Last = IndexNone;
        for (const FMeshSection& Section : InSections)
        {
            FBatch Run = Section.Batch;
            Run.State = static_cast<uint8>((Run.State & ~StateMirrored) | Mirrored);
            const int32 Batch = FindBatch(Run);
            ++Batches[Batch].Count;
            const int32 Record = TakeSection();
            Sections[Record] = {.Primitive = static_cast<uint32>(Index), .Batch = static_cast<uint32>(Batch), .Material = Section.Material, .Lod = Section.Lod};
            MarkChanged(Record, ChangedSections, SectionMarks);
            (Last == IndexNone ? FirstSections[Index] : NextSections[Last]) = Record;
            Last = Record;
            ++SectionCount;
            CasterCount += bCaster ? 1 : 0;
        }
    }
    Meshes[Index] = Mesh;
    Primitives[Index] = Primitive;
    MarkChanged(Index, ChangedPrimitives, PrimitiveMarks);
    MarkCaster(Index);
}

void MInstanceScene::Free(int32 Index)
{
    MarkCaster(Index);
    FreeSections(Index);
    Meshes[Index].Reset();
    Primitives[Index] = {};
    MarkChanged(Index, ChangedPrimitives, PrimitiveMarks);
    FreePrimitives.Add(Index);
}

void MInstanceScene::FreeSections(int32 Index)
{
    const bool bCaster = (Primitives[Index].Flags & FlagCastsShadows) != 0;
    for (int32 Record = FirstSections[Index]; Record != IndexNone;)
    {
        // A batch left without sections is free for another run
        FBatch& Batch = Batches[static_cast<int32>(Sections[Record].Batch)];
        if (--Batch.Count == 0)
        {
            BatchNumbers.Remove((static_cast<uint64>(Batch.Page) << 35) | (static_cast<uint64>(Batch.FirstIndex) << 3) | Batch.State);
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
    int32 Record = FirstSections[Index];
    for (const FMeshSection& Section : InSections)
    {
        if (Record == IndexNone)
        {
            return false;
        }
        const FBatch& Batch = Batches[static_cast<int32>(Sections[Record].Batch)];
        const bool bSame = Batch.Page == Section.Batch.Page && Batch.FirstIndex == Section.Batch.FirstIndex && (Batch.State & ~StateMirrored) == (Section.Batch.State & ~StateMirrored) && Sections[Record].Material == Section.Material && Sections[Record].Lod == Section.Lod;
        if (!bSame)
        {
            return false;
        }
        Record = NextSections[Record];
    }
    return Record == IndexNone;
}

int32 MInstanceScene::TakePrimitive()
{
    if (!FreePrimitives.IsEmpty())
    {
        return FreePrimitives.Pop();
    }
    Primitives.Add({});
    Meshes.Add({});
    FirstSections.Add(IndexNone);
    PrimitiveMarks.Add(0);
    return Primitives.Num() - 1;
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
    if (FirstSections[Index] != IndexNone && (Primitive.Flags & FlagCastsShadows) != 0)
    {
        ChangedCasters.Add({.Center = FVector{Primitive.Sphere[0], Primitive.Sphere[1], Primitive.Sphere[2]}, .Radius = Primitive.Sphere[3]});
    }
}

int32 MInstanceScene::FindBatch(const FBatch& Batch)
{
    // A run is named by its page, where its indices start in the page and its state
    const uint64 Key = (static_cast<uint64>(Batch.Page) << 35) | (static_cast<uint64>(Batch.FirstIndex) << 3) | Batch.State;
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
    Batches[Number] = Batch;
    Batches[Number].Count = 0;
    BatchNumbers.Add(Key, Number);
    bOrderChanged = true;
    return Number;
}
