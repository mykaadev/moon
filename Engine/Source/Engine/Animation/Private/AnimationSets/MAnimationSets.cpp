#include "AnimationSets/MAnimationSets.h"

#include "AnimationSets/Library/FAnimationSets.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Components/MComponentRegistry.h"
#include "DataFiles/MDataLibrary.h"
#include "Meshes/Library/FMeshes.h"
#include "Meshes/Library/FMeshPoses.h"
#include "Poses/Data/FSequenceClip.h"
#include "World/MSession.h"

static constexpr FLogCategory LogAnimation = FLogCategory("Animation");

void MAnimationSets::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeforeRender;
    Types.RegisterSubsystem<MAnimationSets>(MoveTemp(Type));
}

void MAnimationSets::Initialize(MSession& Session)
{
    Assets = &Session.GetSubsystem<MAssetRegistry>();
    Files = &Session.GetSubsystem<MDataLibrary>();
    Flipbooks = &Session.GetSubsystem<MFlipbookLibrary>();
    Loader = Session.FindSubsystem<MAssetLoader>();
}

void MAnimationSets::OnFrame([[maybe_unused]] float DeltaTime)
{
    // A set can change with its base, so all of them are read again
    if (!Assets->GetChangedAssets().IsEmpty())
    {
        Clips.Clear();
        Sets.Clear();
        ++ForgetCount;
    }
    if (Loader != nullptr && Loader->GetMeshReadCount() != ModelReads)
    {
        ModelReads = Loader->GetMeshReadCount();
        Clips.Clear();
    }
}

const FAnimationSet* MAnimationSets::FindSet(FAssetId Id)
{
    if (!Id.IsValid())
    {
        return nullptr;
    }
    if (const TUniquePtr<FAnimationSet>* const Found = Sets.Find(Id))
    {
        return Found->Get();
    }
    TArray<FAssetId> Below;
    return Sets.Add(Id, Read(Id, Below)).Get();
}

TSharedPtr<const FMeshData> MAnimationSets::FindModel(FAssetId Id)
{
    if (Loader == nullptr || !Id.IsValid())
    {
        return nullptr;
    }
    const TSharedPtr<const FMeshData> Data = Loader->FindMeshData(Id);
    if (!Data.IsValid())
    {
        Loader->RequestMeshData(Id);
    }
    return Data;
}

bool MAnimationSets::IsReady(const FAnimationSet& Set)
{
    const auto IsRead = [this](FAssetId Id) { return !Id.IsValid() || FindModel(Id).IsValid() || Loader == nullptr || !Loader->IsLoading(Id); };
    return !Set.Model.IsValid() || (IsRead(Set.Model) && !Set.Sequences.ContainsByPredicate([&IsRead](const FAnimationSequence& Each) { return !IsRead(Each.Model); }));
}

const FMeshClip* MAnimationSets::FindSource(const FAnimationSet& Set, const FAnimationSequence& Sequence, TSharedPtr<const FMeshData>& OutModel)
{
    OutModel = Set.Model.IsValid() && !Sequence.Clip.IsEmpty() ? FindModel(Sequence.Model.IsValid() ? Sequence.Model : Set.Model) : nullptr;
    const int32 Clip = OutModel.IsValid() ? FMeshPoses::FindClip(*OutModel, Sequence.Clip) : IndexNone;
    return Clip != IndexNone ? &OutModel->Clips[Clip] : nullptr;
}

TSharedPtr<const FSequenceClip> MAnimationSets::FindClip(const FAnimationSet& Set, const FAnimationSequence& Sequence, const TSharedPtr<const FMeshData>& Mesh)
{
    const FMadeClip* const Found = Clips.FindByPredicate([&Sequence, &Mesh](const FMadeClip& Each) { return Each.Sequence == &Sequence && Each.Mesh == Mesh.Get(); });
    if (Found != nullptr)
    {
        return Found->Clip;
    }
    TSharedPtr<const FMeshData> Model;
    const FMeshClip* const Source = FindSource(Set, Sequence, Model);
    if (Source == nullptr)
    {
        return nullptr;
    }

    // Nodes of another model are found by their names. What the mesh does not have stays out
    TSharedPtr<FSequenceClip> Made = MakeShared<FSequenceClip>();
    Made->Mesh = Mesh;
    Made->Clip.Name = Source->Name;
    Made->Clip.Length = Source->Length;
    for (const FMeshTrack& Track : Source->Tracks)
    {
        const int32 Node = Model == Mesh ? Track.Node : Model->Nodes.IsValidIndex(Track.Node) ? FMeshes::FindNode(*Mesh, Model->Nodes[Track.Node].Name) : IndexNone;
        if (Node != IndexNone)
        {
            Made->Clip.Tracks.Add(Track);
            Made->Clip.Tracks.Last().Node = Node;
        }
    }
    FMadeClip& Added = Clips.Emplace();
    Added.Sequence = &Sequence;
    Added.Mesh = Mesh.Get();
    Added.Clip = Made;
    return Made;
}

float MAnimationSets::GetLength(const FAnimationSet& Set, const FAnimationSequence& Sequence)
{
    if (Set.Model.IsValid())
    {
        TSharedPtr<const FMeshData> Model;
        const FMeshClip* const Clip = FindSource(Set, Sequence, Model);
        return Clip != nullptr ? Clip->Length : 0.0f;
    }
    for (const FSequencePicture& Picture : Sequence.Pictures)
    {
        if (const FFlipbook* const Flipbook = FindFlipbook(Picture.Flipbook); Flipbook != nullptr && !Flipbook->Frames.IsEmpty())
        {
            return FAnimationSets::GetLength(*Flipbook);
        }
    }
    return 0.0f;
}

TUniquePtr<FAnimationSet> MAnimationSets::Read(FAssetId Id, TArray<FAssetId>& Below)
{
    if (Below.Contains(Id))
    {
        const FAssetEntry* const Entry = Assets->FindAsset(Id);
        FLog::Error(LogAnimation, "The animation set '{}' is its own base. It is used without one.", Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : Id.ToString());
        return nullptr;
    }
    const FAnimationSet* const Own = Files->Find<FAnimationSet>(Id);
    if (Own == nullptr)
    {
        return nullptr;
    }
    Below.Add(Id);
    const TUniquePtr<FAnimationSet> Base = Own->Base.IsValid() ? Read(Own->Base, Below) : nullptr;

    // Reading the base can move the files that are kept, so the own one is found again
    const FAnimationSet& Read = *Files->Find<FAnimationSet>(Id);
    return MakeUnique<FAnimationSet>(Base != nullptr ? FAnimationSets::Merge(*Base, Read) : Read);
}
