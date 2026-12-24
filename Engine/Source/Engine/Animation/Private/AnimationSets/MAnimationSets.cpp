#include "AnimationSets/MAnimationSets.h"

#include "AnimationSets/Library/FAnimationSets.h"
#include "Assets/MAssetRegistry.h"
#include "Components/MComponentRegistry.h"
#include "DataFiles/MDataLibrary.h"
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
}

void MAnimationSets::OnFrame([[maybe_unused]] float DeltaTime)
{
    // A set can change with its base, so all of them are read again
    if (!Assets->GetChangedAssets().IsEmpty())
    {
        Sets.Clear();
        ++ForgetCount;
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

float MAnimationSets::GetLength(const FAnimationSequence& Sequence)
{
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
