#include "World/Flipbooks/Subsystems/SFlipbookLibrarySubsystem.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "World/Flipbooks/Libraries/LFlipbooksLibrary.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Types/FWorldAssetTypes.h"

static constexpr FLogCategory LogFlipbooks = FLogCategory("Assets");

void SFlipbookLibrarySubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeforeRender;
    Types.RegisterSubsystem<SFlipbookLibrarySubsystem>(MoveTemp(Type));
}

void SFlipbookLibrarySubsystem::Initialize(MSession& Session)
{
    Assets = &Session.GetSubsystem<MAssetRegistry>();
}

const FFlipbook* SFlipbookLibrarySubsystem::FindFlipbook(FAssetId Id)
{
    if (const TOptional<FFlipbook>* const Read = Flipbooks.Find(Id))
    {
        return Read->IsSet() ? &Read->GetValue() : nullptr;
    }
    const TResult<FString> Text = Assets->LoadText(Id, FWorldAssetTypes::Flipbook);
    TResult<FFlipbook> Parsed = Text.IsOk() ? LFlipbooksLibrary::Parse(Text.GetValue(), FString::Format("{}", Id)) : TResult<FFlipbook>(Text.GetError());
    if (Parsed.IsError())
    {
        LLogLibrary::Error(LogFlipbooks, "A flipbook cannot be read: {}", Parsed.GetError().Message);
        Flipbooks.Add(Id, TOptional<FFlipbook>());
        return nullptr;
    }
    const TOptional<FFlipbook>& Kept = Flipbooks.Add(Id, Parsed.StealValue());
    return &Kept.GetValue();
}

void SFlipbookLibrarySubsystem::OnFrame([[maybe_unused]] float DeltaTime)
{
    for (const FAssetId Id : Assets->GetChangedAssets())
    {
        Flipbooks.Remove(Id);
    }
}
