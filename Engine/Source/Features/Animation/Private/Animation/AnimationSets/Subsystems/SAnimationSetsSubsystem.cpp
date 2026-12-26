#include "Animation/AnimationSets/Subsystems/SAnimationSetsSubsystem.h"

#include "Animation/AnimationSets/Libraries/LAnimationSetsLibrary.h"
#include "Animation/Poses/Types/FSequenceClip.h"
#include "Assets/Meshes/Libraries/LMeshPosesLibrary.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"

static constexpr FLogCategory LogAnimation = FLogCategory("Animation");

void SAnimationSetsSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeforeRender;
    Types.RegisterSubsystem<SAnimationSetsSubsystem>(MoveTemp(Type));
}

void SAnimationSetsSubsystem::Initialize(MSession& Session)
{
    Assets = &Session.GetSubsystem<MAssetRegistry>();
    Files = &Session.GetSubsystem<SDataLibrarySubsystem>();
    Flipbooks = &Session.GetSubsystem<SFlipbookLibrarySubsystem>();
    Loader = Session.FindSubsystem<MAssetLoader>();
}

void SAnimationSetsSubsystem::OnFrame([[maybe_unused]] float DeltaTime)
{
    // A set can change with its base, so all of them are read again
    if (!Assets->GetChangedAssets().IsEmpty())
    {
        ForgetClips();
        Sets.Clear();
        ++ForgetCount;
    }
    if (Loader != nullptr && Loader->GetMeshReadCount() != ModelReads)
    {
        ModelReads = Loader->GetMeshReadCount();
        ForgetClips();
    }
}

const FAnimationSet* SAnimationSetsSubsystem::FindSet(FAssetId Id)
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

TSharedPtr<const FMeshData> SAnimationSetsSubsystem::FindModel(FAssetId Id)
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

void SAnimationSetsSubsystem::ForgetClips()
{
    Ready.Clear();
    Clips.Clear();
}

const SAnimationSetsSubsystem::FReadySet* SAnimationSetsSubsystem::FindReady(const FAnimationSet& Set) const
{
    return Ready.FindByPredicate([&Set](const FReadySet& Each) { return Each.Set == &Set; });
}

int32 SAnimationSetsSubsystem::GetPlace(const FAnimationSet& Set, const FAnimationSequence& Sequence)
{
    const int64 Place = &Sequence - Set.Sequences.GetData();
    return Place >= 0 && Place < Set.Sequences.Num() ? static_cast<int32>(Place) : IndexNone;
}

bool SAnimationSetsSubsystem::Prepare(const FAnimationSet& Set, const TSharedPtr<const FMeshData>& Mesh)
{
    const FReadySet* Found = FindReady(Set);
    if (Found == nullptr)
    {
        if (!IsReady(Set))
        {
            return false;
        }
        FReadySet Made;
        Made.Set = &Set;
        for (const FAnimationSequence& Sequence : Set.Sequences)
        {
            Made.Lengths.Add(GetLength(Set, Sequence));
            for (const FSequencePicture& Picture : Sequence.Pictures)
            {
                (void)FindFlipbook(Picture.Flipbook);
            }
        }
        Found = &Ready.Emplace(MoveTemp(Made));
    }
    if (Mesh.IsValid() && !Found->Meshes.ContainsByPredicate([&Mesh](const FReadyClips& Each) { return Each.Mesh == Mesh; }))
    {
        FReadyClips Made;
        Made.Mesh = Mesh;
        for (const FAnimationSequence& Sequence : Set.Sequences)
        {
            Made.Clips.Add(MakeClip(Set, Sequence, Mesh));
        }
        Ready[static_cast<int32>(Found - Ready.GetData())].Meshes.Add(MoveTemp(Made));
    }
    return true;
}

bool SAnimationSetsSubsystem::IsReady(const FAnimationSet& Set)
{
    if (FindReady(Set) != nullptr)
    {
        return true;
    }
    const auto IsRead = [this](FAssetId Id) { return !Id.IsValid() || FindModel(Id).IsValid() || Loader == nullptr || !Loader->IsLoading(Id); };
    return !Set.Model.IsValid() || (IsRead(Set.Model) && !Set.Sequences.ContainsByPredicate([&IsRead](const FAnimationSequence& Each) { return !IsRead(Each.Model); }));
}

const FMeshClip* SAnimationSetsSubsystem::FindSource(const FAnimationSet& Set, const FAnimationSequence& Sequence, TSharedPtr<const FMeshData>& OutModel)
{
    OutModel = Set.Model.IsValid() && !Sequence.Clip.IsEmpty() ? FindModel(Sequence.Model.IsValid() ? Sequence.Model : Set.Model) : nullptr;
    const int32 Clip = OutModel.IsValid() ? LMeshPosesLibrary::FindClip(*OutModel, Sequence.Clip) : IndexNone;
    return Clip != IndexNone ? &OutModel->Clips[Clip] : nullptr;
}

TSharedPtr<const FSequenceClip> SAnimationSetsSubsystem::FindClip(const FAnimationSet& Set, const FAnimationSequence& Sequence, const TSharedPtr<const FMeshData>& Mesh)
{
    const int32 Place = GetPlace(Set, Sequence);
    const FReadySet* const Found = Place != IndexNone ? FindReady(Set) : nullptr;
    const FReadyClips* const Made = Found != nullptr ? Found->Meshes.FindByPredicate([&Mesh](const FReadyClips& Each) { return Each.Mesh == Mesh; }) : nullptr;
    return Made != nullptr ? Made->Clips[Place] : MakeClip(Set, Sequence, Mesh);
}

TSharedPtr<const FSequenceClip> SAnimationSetsSubsystem::MakeClip(const FAnimationSet& Set, const FAnimationSequence& Sequence, const TSharedPtr<const FMeshData>& Mesh)
{
    TSharedPtr<const FMeshData> Model;
    const FMeshClip* const Source = FindSource(Set, Sequence, Model);
    if (Source == nullptr)
    {
        return nullptr;
    }
    if (const FMadeClip* const Found = Clips.FindByPredicate([Source, &Mesh](const FMadeClip& Each) { return Each.Source == Source && Each.Mesh == Mesh; }))
    {
        return Found->Clip;
    }

    TSharedPtr<FSequenceClip> Made = MakeShared<FSequenceClip>();
    Made->Mesh = Mesh;
    if (Model == Mesh)
    {
        Made->Model = Model;
        Made->Clip = Source;
    }
    else
    {
        // Nodes of another model are found by their names. What the mesh does not have stays out
        Made->Clip = &Made->Made;
        Made->Made.Name = Source->Name;
        Made->Made.Length = Source->Length;
        for (const FMeshTrack& Track : Source->Tracks)
        {
            const int32 Node = Model->Nodes.IsValidIndex(Track.Node) ? LMeshesLibrary::FindNode(*Mesh, Model->Nodes[Track.Node].Name) : IndexNone;
            if (Node != IndexNone)
            {
                Made->Made.Tracks.Add(Track);
                Made->Made.Tracks.Last().Node = Node;
            }
        }
    }
    FMadeClip& Added = Clips.Emplace();
    Added.Source = Source;
    Added.Model = Model;
    Added.Mesh = Mesh;
    Added.Clip = Made;
    return Made;
}

float SAnimationSetsSubsystem::GetLength(const FAnimationSet& Set, const FAnimationSequence& Sequence)
{
    const int32 Place = GetPlace(Set, Sequence);
    if (const FReadySet* const Found = Place != IndexNone ? FindReady(Set) : nullptr)
    {
        return Found->Lengths[Place];
    }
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
            return LAnimationSetsLibrary::GetLength(*Flipbook);
        }
    }
    return 0.0f;
}

TUniquePtr<FAnimationSet> SAnimationSetsSubsystem::Read(FAssetId Id, TArray<FAssetId>& Below)
{
    if (Below.Contains(Id))
    {
        const FAssetEntry* const Entry = Assets->FindAsset(Id);
        LLogLibrary::Error(LogAnimation, "The animation set '{}' is its own base. It is used without one.", Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : Id.ToString());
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
    return MakeUnique<FAnimationSet>(Base != nullptr ? LAnimationSetsLibrary::Merge(*Base, Read) : Read);
}
