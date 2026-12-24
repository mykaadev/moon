#include "DataFiles/MDataLibrary.h"

#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Components/MComponentRegistry.h"
#include "DataFiles/Library/FDataFiles.h"
#include "World/MSession.h"

static constexpr FLogCategory LogDataLibrary = FLogCategory("Assets");

void MDataLibrary::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeforeRender;
    Types.RegisterSubsystem<MDataLibrary>(MoveTemp(Type));
}

void MDataLibrary::Initialize(MSession& Session)
{
    Assets = &Session.GetSubsystem<MAssetRegistry>();
}

void MDataLibrary::OnFrame([[maybe_unused]] float DeltaTime)
{
    for (const FAssetId Id : Assets->GetChangedAssets())
    {
        Files.Remove(Id);
    }
}

const void* MDataLibrary::Find(FAssetId Id, const FStructInfo& Struct)
{
    if (const MStructObject* const Read = Files.Find(Id); Read != nullptr && (Read->GetStruct() == nullptr || Read->GetStruct() == &Struct))
    {
        return Read->Get();
    }
    MStructObject Values = MStructObject(Struct);
    const FAssetEntry* const Entry = Assets->FindAsset(Id);
    const FAssetTypeDesc* const Type = Entry != nullptr ? Assets->GetAssetTypes().FindDesc(Entry->Type) : nullptr;
    const TResult<FString> Text = Assets->LoadText(Id, Type != nullptr && Type->Struct == &Struct ? Type->Name : FAssetsAssetTypes::Data);
    const TResult<void> Read = Text.IsOk()
        ? FDataFiles::Read(Struct, Values.Get(), *Text, Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : Id.ToString())
        : TResult<void>(Text.GetError());
    if (Read.IsError())
    {
        FLog::Error(LogDataLibrary, "A data file cannot be read: {}", Read.GetError().Message);
        Files.Add(Id, MStructObject());
        return nullptr;
    }
    return Files.Add(Id, MoveTemp(Values)).Get();
}
