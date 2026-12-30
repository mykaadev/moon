#include "Rendering/Objects/MInstanceScene.h"

#include "Assets/Materials/Libraries/LMaterialsLibrary.h"
#include "Assets/Meshes/Types/FMeshPose.h"
#include "Core/Math/Types/FMatrix44.h"
#include "Core/Math/Types/FPlane.h"
#include "Rendering/Assets/AMaterialAsset.h"
#include "Rendering/Assets/AStaticMeshAsset.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Libraries/LWindFieldLibrary.h"
#include "Rendering/MaterialGraphs/Objects/MMaterialShader.h"
#include "Rendering/Types/RenderingTypes.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

MInstanceScene::MInstanceScene(uint64 InSerial) : Serial(InSerial)
{
}

MInstanceScene::FPrimitive MInstanceScene::MakePrimitive(const AStaticMeshAsset& Mesh, int32 Part, const FRenderMesh& Instance)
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
    const bool bPosed = Mesh.Rest.IsValid() && Instance.Pose.IsValid();
    const FVector BoundsMin = bPart ? Mesh.Parts[Part].BoundsMin : (bPosed ? Instance.Pose->BoundsMin : Mesh.BoundsMin);
    const FVector BoundsMax = bPart ? Mesh.Parts[Part].BoundsMax : (bPosed ? Instance.Pose->BoundsMax : Mesh.BoundsMax);
    const FVector Center = Transform.TransformPosition((BoundsMin + BoundsMax) * 0.5f);
    const float LargestScale = LMathLibrary::Max(
        LMathLibrary::Abs(Transform.Scale.X), LMathLibrary::Max(LMathLibrary::Abs(Transform.Scale.Y), LMathLibrary::Abs(Transform.Scale.Z)));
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
    Primitive.Cell = static_cast<uint32>(LMathLibrary::Max(Instance.Cell, 0));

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
        if (LMathLibrary::BitCast<uint32>(A.Rows[Index / 4][Index % 4]) != LMathLibrary::BitCast<uint32>(B.Rows[Index / 4][Index % 4]))
        {
            return false;
        }
    }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        if (LMathLibrary::BitCast<uint32>(A.Sphere[Index]) != LMathLibrary::BitCast<uint32>(B.Sphere[Index]))
        {
            return false;
        }
    }
    return A.Cell == B.Cell && (A.Flags & FlagKeepsRoundEdges) == (B.Flags & FlagKeepsRoundEdges);
}

TArray<MInstanceScene::FMeshSection> MInstanceScene::MakeSections(
    const AStaticMeshAsset& Mesh, int32 Part, const AMaterialAsset* Material)
{
    TArray<FMeshSection> Sections;
    Sections.Reserve(Mesh.Sections.Num());
    const FVector Corner = Mesh.Parts.IsValidIndex(Part) ? Mesh.Parts[Part].BoundsMin : Mesh.GridStart;
    for (const AStaticMeshAsset::FSection& Section : Mesh.Sections)
    {
        if (Section.Part != Part)
        {
            continue;
        }

        FMeshSection Run;
        Run.Page = Mesh.Range->Page;
        Run.IndexPage = Mesh.Range->IndexPage;
        Run.VertexOffset = static_cast<int32>(Mesh.Range->FirstVertex);
        // A copy without all corners has only those of the simplest triangles for sure
        const bool bSimplest = Mesh.CornerLevel > 0;
        Run.FirstIndex = Mesh.Range->FirstIndex + (bSimplest ? Section.FirstSimplest : Section.FirstIndex);
        Run.IndexCount = bSimplest ? Section.SimplestCount : Section.IndexCount;
        const bool bMasked = Material != nullptr ? Material->bMasked : Section.bMasked;
        const bool bTwoSided = Material != nullptr && Material->Sides != EMaterialSides::Mesh
            ? Material->Sides != EMaterialSides::Front
            : Section.bTwoSided;
        const EMaterialKind Kind = Material != nullptr ? Material->Kind : Section.Kind;
        Run.State = static_cast<uint8>((bMasked ? StateMasked : 0) | (bTwoSided ? StateTwoSided : 0) | static_cast<uint8>(Kind) << KindShift);
        const bool bOwnShader = Material != nullptr && Material->Shader.IsValid() && (bMasked || Kind != EMaterialKind::Solid);
        Run.Graph = bOwnShader ? Material->Shader->GetNumber() : 0;
        Run.Material = Material != nullptr ? Material->Range->FirstMaterial : Section.Material;
        Run.Wind = Section.Wind;
        Run.LastPositions = Mesh.Range->LastPositions;
        Run.Corner = Corner;
        Run.ClusterFlags = IsSolid(Run) ? 0u : NoShadow;

        // A single cluster is the whole run, which is culled as a mesh already
        if (Section.ClusterCount > 1)
        {
            Run.Clusters = Mesh.Range->Clusters + static_cast<uint64>(Section.FirstCluster) * sizeof(FGpuCluster);
            Run.ClusterCount = static_cast<uint32>(Section.ClusterCount);
            Run.ClusterFlags |= Mesh.Rest.IsValid()
                ? PosedClusters
                : (bTwoSided ? 0u : ConeCamera) | (Section.bClosed && !bMasked ? ConeShadow : 0u);
            Run.MostShown = static_cast<uint32>(Section.MostShown);
            Run.LeastError = bSimplest ? Mesh.Rest->CornerLevels[Mesh.CornerLevel].Error : 0.0f;
            Run.Groups = Mesh.Range->ClusterGroups + static_cast<uint64>(Section.FirstGroup) * sizeof(FGpuClusterGroup);
            Run.GroupCount = static_cast<uint32>(Section.GroupCount);
            Run.Blocks = Mesh.Range->ClusterBlocks + static_cast<uint64>(Section.FirstBlock) * sizeof(FGpuClusterBlock);
            Run.DetailCenter = Section.DetailCenter;
            Run.DetailRadius = Section.DetailRadius;
        }
        Sections.Add(Run);
    }
    return Sections;
}

void MInstanceScene::Set(int32 Slot, const TSharedPtr<const AStaticMeshAsset>& Mesh,
    const TSharedPtr<const AMaterialAsset>& Material, TArrayView<const FMeshSection> InSections, int32 Part, const FPrimitive& InPrimitive,
    const TSharedPtr<const FMeshPose>& Pose)
{
    ENGINE_CHECKF(Slot >= 0, "An instance needs a slot.");
    AddPrimitives(Slot);
    FPrimitive Primitive = InPrimitive;
    bool bSolid = false;
    bool bWater = false;
    for (const FMeshSection& Section : InSections)
    {
        bSolid = bSolid || IsSolid(Section);
        bWater = bWater || GetKind(Section.State) == EMaterialKind::Water;
    }
    if (!bSolid)
    {
        Primitive.Flags &= ~FlagCastsShadows;
    }

    // Sent again just where it was, showing the same cell, it changes no shadow
    const FPrimitive& Old = Primitives[Slot];
    const bool bPlaced = FirstSections[Slot] != IndexNone;
    const bool bSameSections = HasSameSections(Slot, InSections, Primitive.Flags);
    const bool bNewPose = Pose != Poses[Slot] || Mesh != Meshes[Slot];
    const bool bSameRules = GetRules(Old.Flags) == GetRules(Primitive.Flags);
    const bool bSamePlace = bPlaced && bSameSections && bSameRules && HasSamePlace(Old, Primitive) && (!Pose.IsValid() || !bNewPose);
    float Moved = LMathLibrary::MaxFloat;
    if (bPlaced && bSameSections && bSameRules && Old.Cell == Primitive.Cell && ((Old.Flags ^ Primitive.Flags) & FlagCastsShadows) == 0)
    {
        Moved = GetMoved(Old, Primitive) + (Pose.IsValid() && bNewPose ? PoseMoves * Primitive.Sphere[3] : 0.0f);
    }
    if (!bSamePlace)
    {
        MarkCaster(Slot, Moved);
    }
    if (!bSameSections)
    {
        FreeSections(Slot);
        AddSections(Slot, InSections, Primitive.Flags);
    }
    if (Pose.IsValid() && bNewPose)
    {
        const bool bNew = Mesh != Meshes[Slot] || PoseMarks[Slot] == PoseNew;
        MarkPose(Slot, bNew ? PoseNew : PoseChanged);
    }
    Poses[Slot] = Pose;
    SetPosed(Slot, Pose.IsValid());
    (void)SetListed(Slot, bWater, WaterSlots, WaterPlaces);
    (void)SetListed(Slot, Material.IsValid() && Material->bHolesMove, MovingHoleSlots, MovingHolePlaces);
    (void)SetListed(Slot, Material.IsValid() && !Material->HoleValues.IsEmpty(), ValuedHoleSlots, ValuedHolePlaces);
    if (Mesh != Meshes[Slot])
    {
        MeshesBefore[Slot].Reset();
    }
    Meshes[Slot] = Mesh;
    Materials[Slot] = Material;
    Parts[Slot] = Part;
    Primitives[Slot] = Primitive;
    SetSwaying(Slot, InSections);
    GroupSections(Slot);
    MarkChanged(Slot, ChangedPrimitives, PrimitiveMarks);
    if (!bSamePlace)
    {
        MarkCaster(Slot, Moved);
    }
}

bool MInstanceScene::Move(int32 Slot, const AStaticMeshAsset& Mesh, const AMaterialAsset* Material, int32 Part, const FPrimitive& InPrimitive)
{
    static constexpr uint32 SectionFlags = FlagCastsShadows | FlagMirrored | FlagAskedRules;
    static constexpr uint32 KeptFlags = FlagMovesOnGpu | 0xFFu << RulesShift | 0xFFFFu << SwayShift;
    FPrimitive Primitive = InPrimitive;
    if (Primitives.IsValidIndex(Slot) && (Primitives[Slot].Flags & FlagCastsShadows) == 0 && !HasSolidSection(Slot))
    {
        Primitive.Flags &= ~FlagCastsShadows;
    }
    if (!Primitives.IsValidIndex(Slot) || FirstSections[Slot] == IndexNone || Meshes[Slot].Get() != &Mesh || Materials[Slot].Get() != Material
        || Parts[Slot] != Part || Poses[Slot].IsValid() || ((Primitives[Slot].Flags ^ Primitive.Flags) & SectionFlags) != 0
        || ((Primitive.Flags & FlagAskedRules) != 0 && GetRules(Primitives[Slot].Flags) != GetRules(Primitive.Flags)))
    {
        return false;
    }
    const bool bSamePlace = HasSamePlace(Primitives[Slot], Primitive);
    const float Moved = Primitives[Slot].Cell == Primitive.Cell ? GetMoved(Primitives[Slot], Primitive) : LMathLibrary::MaxFloat;
    if (!bSamePlace)
    {
        MarkCaster(Slot, Moved);
    }
    const uint32 Kept = Primitives[Slot].Flags & KeptFlags;
    Primitives[Slot] = Primitive;

    // Its sections are the same, so the same rules fit it, and the wind still moves it the same way
    Primitives[Slot].Flags |= Kept;
    MarkChanged(Slot, ChangedPrimitives, PrimitiveMarks);
    if (!bSamePlace)
    {
        GroupSections(Slot);
        MarkCaster(Slot, Moved);
    }
    return true;
}

void MInstanceScene::AddSections(int32 Slot, TArrayView<const FMeshSection> InSections, uint32 Flags)
{
    const bool bCaster = (Flags & FlagCastsShadows) != 0;
    const uint8 Mirrored = (Flags & FlagMirrored) != 0 ? StateMirrored : 0;
    int32 Last = IndexNone;
    for (const FMeshSection& Section : InSections)
    {
        const int32 Batch = FindBatch(Section, static_cast<uint8>(Section.State | Mirrored), Slot);
        ++Batches[Batch].Count;
        const int32 Record = TakeSection();
        FSection& Placed = Sections[Record];
        Placed.Primitive = static_cast<uint32>(Slot);
        Placed.Batch = static_cast<uint32>(Batch);
        Placed.Material = Section.Material;
        Placed.SeenClusters = TakeSeenWords(Section.ClusterCount);
        MarkChanged(Record, ChangedSections, SectionMarks);
        (Last == IndexNone ? FirstSections[Slot] : NextSections[Last]) = Record;
        Last = Record;
        ++SectionCount;
        CasterCount += bCaster && IsSolid(Section) ? 1 : 0;
    }
}

void MInstanceScene::GroupSections(int32 Index)
{
    // Its sphere has room for any wind, so a gust changes no group
    const FPrimitive& Primitive = Primitives[Index];
    MSceneGroups::FMember Member;
    Member.Center = FVector(Primitive.Sphere[0], Primitive.Sphere[1], Primitive.Sphere[2]);
    Member.Radius = Primitive.Sphere[3] + GetSwayReach(Index);
    Member.Kinds = Primitive.Flags & GroupedFlags;
    for (int32 Record = FirstSections[Index]; Record != IndexNone; Record = NextSections[Record])
    {
        Groups.Set(Record, Member);
    }
}

void MInstanceScene::Remove(int32 Slot)
{
    if (!Primitives.IsValidIndex(Slot) || (FirstSections[Slot] == IndexNone && !Meshes[Slot].IsValid()))
    {
        return;
    }
    MarkCaster(Slot, LMathLibrary::MaxFloat);
    FreeSections(Slot);
    Meshes[Slot].Reset();
    Materials[Slot].Reset();
    Poses[Slot].Reset();
    MeshesBefore[Slot].Reset();
    SetPosed(Slot, false);
    (void)SetListed(Slot, false, WaterSlots, WaterPlaces);
    (void)SetListed(Slot, false, MovingHoleSlots, MovingHolePlaces);
    (void)SetListed(Slot, false, ValuedHoleSlots, ValuedHolePlaces);
    SetSwaying(Slot, {});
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
    TArray<int32> Moved = MoveTemp(ChangedPoses);
    ChangedPoses.Clear();
    for (const int32 Index : Moved)
    {
        const uint8 Mark = PoseMarks[Index];
        PoseMarks[Index] = 0;
        MeshesBefore[Index].Reset();
        if (!Poses[Index].IsValid())
        {
            continue;
        }
        if (Unseen[Index] != 0)
        {
            // Asked for until a view shows it, and then it comes from nowhere
            MarkPose(Index, PoseNew);
        }
        else if (Mark != PoseStopped)
        {
            // What moved now is asked for once more, and then rests
            MarkPose(Index, PoseStopped);
        }
    }
    ChangedPrimitives.Clear();
    ChangedSections.Clear();
    Groups.FinishChanges();
    FinishedCasters = MoveTemp(ChangedCasters);
    ChangedCasters.Clear();
    ++ChangeSerial;
}

TSharedPtr<const AStaticMeshAsset> MInstanceScene::FindPosed(int32 Slot, const AStaticMeshAsset* Rest) const
{
    const bool bFound = Meshes.IsValidIndex(Slot) && Meshes[Slot].IsValid() && Meshes[Slot]->Rest.Get() == Rest;
    return bFound ? Meshes[Slot] : nullptr;
}

TArray<MInstanceScene::FPosedMesh> MInstanceScene::GetPosedMeshes() const
{
    TArray<FPosedMesh> Posed;
    Posed.Reserve(ChangedPoses.Num());
    for (const int32 Index : ChangedPoses)
    {
        if (Poses[Index].IsValid() && Unseen[Index] == 0)
        {
            FPosedMesh& Mesh = Posed.Emplace();
            Mesh.Range = Meshes[Index]->Range.Get();
            Mesh.Rest = Meshes[Index]->Rest->Range.Get();
            Mesh.CornerCount = Meshes[Index]->CornerCount;
            Mesh.Pose = Poses[Index].Get();
            if (PoseMarks[Index] != PoseNew)
            {
                const AStaticMeshAsset& Before = MeshesBefore[Index].IsValid() ? *MeshesBefore[Index] : *Meshes[Index];
                Mesh.Before = Before.Range.Get();
                Mesh.BeforeCount = LMathLibrary::Min(Before.CornerCount, Mesh.CornerCount);
            }
        }
    }
    return Posed;
}

void MInstanceScene::ChangePosedMesh(int32 Slot, const TSharedPtr<const AStaticMeshAsset>& Mesh)
{
    // The corners it had tell where those of the new one come from
    if (!MeshesBefore[Slot].IsValid())
    {
        MeshesBefore[Slot] = Meshes[Slot];
    }
    Meshes[Slot] = Mesh;
    FreeSections(Slot);
    const TArray<FMeshSection> Runs = MakeSections(*Mesh, IndexNone, Materials[Slot].Get());
    AddSections(Slot, Runs, Primitives[Slot].Flags);
    GroupSections(Slot);
    MarkPose(Slot, PoseMarks[Slot] == PoseNew ? PoseNew : PoseChanged);
}

void MInstanceScene::SetSeen(int32 Slot, bool bSeen)
{
    // Its shadow may have been drawn with the corners it had when it was last seen
    if (bSeen && Unseen[Slot] != 0 && PoseMarks[Slot] != 0)
    {
        MarkCaster(Slot, LMathLibrary::MaxFloat);
    }
    Unseen[Slot] = bSeen ? 0 : 1;
}

float MInstanceScene::GetLargestScale(const FPrimitive& Primitive)
{
    float Largest = 0.0f;
    for (int32 Column = 0; Column < 3; ++Column)
    {
        Largest = LMathLibrary::Max(Largest, FVector(Primitive.Rows[0][Column], Primitive.Rows[1][Column], Primitive.Rows[2][Column]).Length());
    }
    return Largest;
}

float MInstanceScene::GetSwayReach(int32 Slot) const
{
    if (SwayNumbers[Slot] == 0)
    {
        return 0.0f;
    }
    const FSwayKind& Kind = SwayKinds[SwayNumbers[Slot] - 1];
    const float Length = GetSwayingLength(Slot);
    return LMathLibrary::Max(LWindFieldLibrary::GetFarthest(Kind.Most[0], Length), LWindFieldLibrary::GetFarthest(Kind.Most[1], Length));
}

void MInstanceScene::SetPosed(int32 Index, bool bPosed)
{
    if (SetListed(Index, bPosed, PosedSlots, PosedPlaces) && bPosed)
    {
        Unseen[Index] = 0;
    }
}

bool MInstanceScene::SetListed(int32 Index, bool bListed, TArray<int32>& Slots, TArray<int32>& Places)
{
    int32& Place = Places[Index];
    if (bListed == (Place != IndexNone))
    {
        return false;
    }
    if (bListed)
    {
        Place = Slots.Num();
        Slots.Add(Index);
        return true;
    }

    // The last one takes the free place
    const int32 Last = Slots.Pop();
    if (Last != Index)
    {
        Slots[Place] = Last;
        Places[Last] = Place;
    }
    Place = IndexNone;
    return true;
}

void MInstanceScene::MarkMovingHoles(float Time, const FVector& Eye)
{
    if (MovingHoleSlots.IsEmpty() || (Time == HoleTime && Eye == HoleEye))
    {
        return;
    }
    HoleTime = Time;
    HoleEye = Eye;
    for (const int32 Slot : MovingHoleSlots)
    {
        MarkCaster(Slot, LMathLibrary::MaxFloat);
    }
}

void MInstanceScene::MarkValuedHoles(const TArray<FDrawSceneValue>& Values)
{
    if (ValuedHoleSlots.IsEmpty())
    {
        return;
    }
    TArray<int32> Changed;
    for (int32 Place = 0; Place < Values.Num(); ++Place)
    {
        if (Place >= HoleValues.Num() || !(HoleValues[Place] == Values[Place]))
        {
            Changed.Add(Place);
        }
    }
    if (Changed.IsEmpty())
    {
        return;
    }
    HoleValues = Values;
    for (const int32 Slot : ValuedHoleSlots)
    {
        if (Materials[Slot]->HoleValues.ContainsByPredicate([&Changed](int32 Place) { return Changed.Contains(Place); }))
        {
            MarkCaster(Slot, LMathLibrary::MaxFloat);
        }
    }
}

void MInstanceScene::MarkPose(int32 Index, uint8 Mark)
{
    if (PoseMarks[Index] == 0)
    {
        ChangedPoses.Add(Index);
    }
    PoseMarks[Index] = Mark;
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
                if (A.Run.IndexPage != B.Run.IndexPage)
                {
                    return A.Run.IndexPage < B.Run.IndexPage;
                }
                if (A.Run.State != B.Run.State)
                {
                    return A.Run.State < B.Run.State;
                }
                if (A.Run.Graph != B.Run.Graph)
                {
                    return A.Run.Graph < B.Run.Graph;
                }
                if (A.Run.FirstIndex != B.Run.FirstIndex)
                {
                    return A.Run.FirstIndex < B.Run.FirstIndex;
                }
                return A.Run.VertexOffset != B.Run.VertexOffset ? A.Run.VertexOffset < B.Run.VertexOffset : Left < Right;
            });
        bOrderChanged = false;
    }
    return BatchOrder;
}

bool MInstanceScene::IsWaterSeen(const FSceneView& View, const FMatrix44& ViewProjection) const
{
    const TStaticArray<FPlane, 6> Planes = LRenderViewsLibrary::GetCullPlanes(View, ViewProjection);
    return WaterSlots.ContainsByPredicate([&](int32 Slot)
    {
        return IsSeen(Slot, View.Eye, Planes);
    });
}

TArray<int32> MInstanceScene::FindSeenGlass(const FSceneView& View, const FMatrix44& ViewProjection)
{
    TArray<int32> Seen;
    const TArrayView<const int32> Order = GetBatchOrder();
    if (GlassCount == 0)
    {
        return Seen;
    }
    const TStaticArray<FPlane, 6> Planes = LRenderViewsLibrary::GetCullPlanes(View, ViewProjection);
    TArray<float> Distances;
    Distances.SetNum(Order.Num());
    for (int32 Draw = 0; Draw < Order.Num(); ++Draw)
    {
        const int32 Slot = Batches[Order[Draw]].Primitive;
        if (Slot != IndexNone && IsSeen(Slot, View.Eye, Planes))
        {
            // As far as its middle is from the eye, or from the picture without perspective
            const float* const Sphere = Primitives[Slot].Sphere;
            const FVector Place = FVector(Sphere[0], Sphere[1], Sphere[2]) - View.Eye;
            Distances[Draw] = View.IsPerspective() ? Place.LengthSquared() : FVector::DotProduct(Place, View.GetForward());
            Seen.Add(Draw);
        }
    }
    Seen.Sort([&Distances](int32 Left, int32 Right)
    {
        return Distances[Left] != Distances[Right] ? Distances[Left] > Distances[Right] : Left < Right;
    });
    return Seen;
}

bool MInstanceScene::IsSeen(int32 Slot, const FVector& Eye, const TStaticArray<FPlane, 6>& Planes) const
{
    // The test that the culling shader does
    const float* const Sphere = Primitives[Slot].Sphere;
    const FVector Place = FVector(Sphere[0], Sphere[1], Sphere[2]) - Eye;
    const float Radius = Sphere[3] + GetSwayReach(Slot);
    for (const FPlane& Plane : Planes)
    {
        if (Plane.GetDistance(Place) < -Radius)
        {
            return false;
        }
    }
    return true;
}

bool MInstanceScene::IsSolid(const FMeshSection& Section)
{
    return !LMaterialsLibrary::GetRules(GetKind(Section.State)).bSeeThrough;
}

bool MInstanceScene::HasSolidSection(int32 Slot) const
{
    for (int32 Record = FirstSections[Slot]; Record != IndexNone; Record = NextSections[Record])
    {
        if (IsSolid(Batches[static_cast<int32>(Sections[Record].Batch)].Run))
        {
            return true;
        }
    }
    return false;
}

void MInstanceScene::FreeSections(int32 Index)
{
    const bool bCaster = (Primitives[Index].Flags & FlagCastsShadows) != 0;
    for (int32 Record = FirstSections[Index]; Record != IndexNone;)
    {
        // A batch left without sections is free for another run
        FBatch& Batch = Batches[static_cast<int32>(Sections[Record].Batch)];
        FreeSeenWords(Sections[Record].SeenClusters, Batch.Run.ClusterCount);
        CasterCount -= bCaster && IsSolid(Batch.Run) ? 1 : 0;
        if (--Batch.Count == 0)
        {
            if (Batch.Primitive == IndexNone)
            {
                BatchNumbers.Remove(GetBatchKey(Batch.Run, Batch.Run.State));
            }
            else
            {
                Batch.Primitive = IndexNone;
                --GlassCount;
            }
            FreeBatches.Add(static_cast<int32>(Sections[Record].Batch));
            bOrderChanged = true;
        }
        const int32 Next = NextSections[Record];
        Sections[Record] = {};
        NextSections[Record] = IndexNone;
        Groups.Remove(Record);
        MarkChanged(Record, ChangedSections, SectionMarks);
        FreeSectionRecords.Add(Record);
        --SectionCount;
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
        const bool bSame = GetBatchKey(Batch.Run, Batch.Run.State) == GetBatchKey(Section, static_cast<uint8>(Section.State | Mirrored))
            && Batch.Run.Clusters == Section.Clusters
            && Sections[Record].Material == Section.Material;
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
        Poses.Add({});
        Parts.Add(IndexNone);
        SwayNumbers.Add(0);
        FirstSections.Add(IndexNone);
        PrimitiveMarks.Add(0);
        PoseMarks.Add(0);
        MeshesBefore.Add({});
        Unseen.Add(0);
        PosedPlaces.Add(IndexNone);
        WaterPlaces.Add(IndexNone);
        MovingHolePlaces.Add(IndexNone);
        ValuedHolePlaces.Add(IndexNone);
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

float MInstanceScene::GetMoved(const FPrimitive& Old, const FPrimitive& New)
{
    // The way of the middle, and as far as its turn and its scale move the farthest point around that
    float Way = 0.0f;
    float Turn = 0.0f;
    for (int32 Row = 0; Row < 3; ++Row)
    {
        const float Step = New.Sphere[Row] - Old.Sphere[Row];
        Way += Step * Step;
        for (int32 Column = 0; Column < 3; ++Column)
        {
            const float Change = New.Rows[Row][Column] - Old.Rows[Row][Column];
            Turn += Change * Change;
        }
    }
    const float Radius = New.Sphere[3] / LMathLibrary::Max(GetLargestScale(New), 1.0e-6f);
    return LMathLibrary::Sqrt(Way) + LMathLibrary::Sqrt(Turn) * Radius;
}

void MInstanceScene::MarkCaster(int32 Index, float Moved)
{
    const FPrimitive& Primitive = Primitives[Index];
    if (FirstSections[Index] != IndexNone && (Primitive.Flags & FlagCastsShadows) != 0)
    {
        FChangedCaster Caster;
        Caster.Center = FVector(Primitive.Sphere[0], Primitive.Sphere[1], Primitive.Sphere[2]);
        Caster.Radius = Primitive.Sphere[3];
        Caster.Radius += GetSwayReach(Index);
        Caster.Moved = Moved;
        Caster.Rules = GetRules(Primitive.Flags);
        ChangedCasters.Add(Caster);
    }
}

float MInstanceScene::GetSwayingLength(int32 Index) const
{
    const FPrimitive& Primitive = Primitives[Index];
    const FVector Held(Primitive.Rows[0][3], Primitive.Rows[1][3], Primitive.Rows[2][3]);
    const FVector Center(Primitive.Sphere[0], Primitive.Sphere[1], Primitive.Sphere[2]);
    return (Center - Held).Length() + Primitive.Sphere[3];
}

int32 MInstanceScene::FindSwayKind(const FWindSway (&Most)[2])
{
    int32 Free = IndexNone;
    for (int32 Index = 0; Index < SwayKinds.Num(); ++Index)
    {
        const FSwayKind& Kind = SwayKinds[Index];
        if (Kind.Count > 0 && Kind.Most[0] == Most[0] && Kind.Most[1] == Most[1])
        {
            return Index;
        }
        Free = Kind.Count == 0 ? Index : Free;
    }
    if (Free == IndexNone)
    {
        Free = SwayKinds.Add(FSwayKind());
        ENGINE_CHECKF(Free < 65535, "Too many meshes of one scene sway in different ways.");
    }
    SwayKinds[Free].Most[0] = Most[0];
    SwayKinds[Free].Most[1] = Most[1];
    return Free;
}

void MInstanceScene::SetSwaying(int32 Index, TArrayView<const FMeshSection> InSections)
{
    FWindSway Most[2];
    Most[1].HeldAt = EWindHold::Top;
    for (const FMeshSection& Section : InSections)
    {
        if (Section.Wind.Sways())
        {
            FWindSway& Held = Most[static_cast<int32>(Section.Wind.HeldAt)];
            Held.Swings = Held.Sways() ? LMathLibrary::Max(Held.Swings, Section.Wind.Swings) : Section.Wind.Swings;
            Held.Bend = LMathLibrary::Max(Held.Bend, Section.Wind.Bend);
            Held.Flutter = LMathLibrary::Max(Held.Flutter, Section.Wind.Flutter);
        }
    }
    uint16& Number = SwayNumbers[Index];
    if (Number != 0)
    {
        --SwayKinds[Number - 1].Count;
        Number = 0;
    }
    if (Most[0].Sways() || Most[1].Sways())
    {
        const int32 Kind = FindSwayKind(Most);
        ++SwayKinds[Kind].Count;
        Number = static_cast<uint16>(Kind + 1);
        Primitives[Index].Flags |= FlagMovesOnGpu | static_cast<uint32>(Number) << SwayShift;
    }
    while (!SwayKinds.IsEmpty() && SwayKinds[SwayKinds.Num() - 1].Count == 0)
    {
        SwayKinds.Pop();
    }
}

int32 MInstanceScene::FindBatch(const FMeshSection& Section, uint8 State, int32 Slot)
{
    const bool bSorted = LMaterialsLibrary::GetRules(GetKind(State)).bSorted;
    const FBatchKey Key = GetBatchKey(Section, State);
    if (const int32* Found = bSorted ? nullptr : BatchNumbers.Find(Key))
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
    if (bSorted)
    {
        Batch.Primitive = Slot;
        ++GlassCount;
    }
    else
    {
        BatchNumbers.Add(Key, Number);
    }
    bOrderChanged = true;
    return Number;
}

MInstanceScene::FBatchKey MInstanceScene::GetBatchKey(const FMeshSection& Section, uint8 State)
{
    FBatchKey Key;
    Key.Page = Section.Page;
    Key.VertexOffset = Section.VertexOffset;
    Key.FirstIndex = Section.FirstIndex;
    Key.Graph = Section.Graph;
    Key.State = State;
    return Key;
}

