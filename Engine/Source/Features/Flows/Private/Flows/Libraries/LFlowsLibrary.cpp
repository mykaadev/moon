#include "Flows/Libraries/LFlowsLibrary.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"

const FFlow* LFlowsLibrary::Find(SDataLibrarySubsystem& Files, const MAssetRegistry& Assets, FAssetId Id)
{
    const FAssetEntry* const Entry = Assets.FindAsset(Id);
    const FAssetTypeDesc* const Type = Entry != nullptr ? Assets.GetAssetTypes().FindDesc(Entry->Type) : nullptr;
    const bool bFlow = Type != nullptr && Type->Struct != nullptr && Assets.GetAssetTypes().IsA(Type->Name, FName("Flow"));
    return bFlow ? static_cast<const FFlow*>(Files.Find(Id, *Type->Struct)) : nullptr;
}
