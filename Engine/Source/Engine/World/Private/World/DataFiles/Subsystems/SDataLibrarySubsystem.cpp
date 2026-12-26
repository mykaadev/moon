#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"

static constexpr FLogCategory LogDataLibrary = FLogCategory("Assets");

void SDataLibrarySubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeforeRender;
    Types.RegisterSubsystem<SDataLibrarySubsystem>(MoveTemp(Type));
}

void SDataLibrarySubsystem::Initialize(MSession& Session)
{
    Assets = &Session.GetSubsystem<MAssetRegistry>();
}

void SDataLibrarySubsystem::OnFrame([[maybe_unused]] float DeltaTime)
{
    for (const FAssetId Id : Assets->GetChangedAssets())
    {
        Files.Remove(Id);
    }
}

const void* SDataLibrarySubsystem::Find(FAssetId Id, const FStructInfo& Struct)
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
        ? LDataFilesLibrary::Read(Struct, Values.Get(), *Text, Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : Id.ToString())
        : TResult<void>(Text.GetError());
    if (Read.IsError())
    {
        LLogLibrary::Error(LogDataLibrary, "A data file cannot be read: {}", Read.GetError().Message);
        Files.Add(Id, MStructObject());
        return nullptr;
    }
    return Files.Add(Id, MoveTemp(Values)).Get();
}
