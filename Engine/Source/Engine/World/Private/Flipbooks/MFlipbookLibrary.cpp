#include "Flipbooks/MFlipbookLibrary.h"

#include "Assets/MAssetRegistry.h"
#include "Components/MComponentRegistry.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "World/FWorldAssetTypes.h"
#include "World/MSession.h"

static constexpr FLogCategory LogFlipbooks = FLogCategory("Assets");

void MFlipbookLibrary::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeforeRender;
    Types.RegisterSubsystem<MFlipbookLibrary>(MoveTemp(Type));
}

void MFlipbookLibrary::Initialize(MSession& Session)
{
    Assets = &Session.GetSubsystem<MAssetRegistry>();
}

const FFlipbook* MFlipbookLibrary::FindFlipbook(FAssetId Id)
{
    if (const TOptional<FFlipbook>* const Read = Flipbooks.Find(Id))
    {
        return Read->IsSet() ? &Read->GetValue() : nullptr;
    }
    const TResult<FString> Text = Assets->LoadText(Id, FWorldAssetTypes::Flipbook);
    TResult<FFlipbook> Parsed = Text.IsOk() ? FFlipbooks::Parse(Text.GetValue(), FString::Format("{}", Id)) : TResult<FFlipbook>(Text.GetError());
    if (Parsed.IsError())
    {
        FLog::Error(LogFlipbooks, "A flipbook cannot be read: {}", Parsed.GetError().Message);
        Flipbooks.Add(Id, TOptional<FFlipbook>());
        return nullptr;
    }
    const TOptional<FFlipbook>& Kept = Flipbooks.Add(Id, Parsed.StealValue());
    return &Kept.GetValue();
}

void MFlipbookLibrary::OnFrame([[maybe_unused]] float DeltaTime)
{
    for (const FAssetId Id : Assets->GetChangedAssets())
    {
        Flipbooks.Remove(Id);
    }
}
