#pragma once

#include "CoreMinimal.h"
#include "Modules/MRegistry.h"

// A registry of descs found by one FName member, Key. A lookup is one hash; a second desc with
// the same key stops registration and names both modules
//
//     class MAssetEditors final : public TKeyedRegistry<FAssetEditorDesc, &FAssetEditorDesc::Type> {};
template <typename DescType, FName DescType::* Key>
class TKeyedRegistry : public MRegistry
{
public: // Functions
    /** Adds Desc. Checks that its key is new, naming both modules otherwise */
    void Register(DescType Desc)
    {
        const FName DescKey = Desc.*Key;
        const int32* const Found = Indices.Find(DescKey.GetTypeHash());
        CheckRegister(DescKey, Found != nullptr ? &(Descs[*Found].*Key) : nullptr,
            Found != nullptr ? FStringView(Modules[*Found]) : FStringView());
        Indices.Add(DescKey.GetTypeHash(), Descs.Num());
        Descs.Add(MoveTemp(Desc));
        Modules.Add(FString(GetRegisteringModule()));
    }

    /** The desc registered under DescKey, or null */
    [[nodiscard]] const DescType* FindDesc(FName DescKey) const
    {
        const int32* const Found = Indices.Find(DescKey.GetTypeHash());
        return Found != nullptr ? &Descs[*Found] : nullptr;
    }

    /** Every registered desc, in registration order */
    [[nodiscard]] const TArray<DescType>& GetAll() const { return Descs; }

private: // Variables
    /** The registered descs */
    TArray<DescType> Descs;

    /** The index of each desc in Descs, by its key's hash */
    TMap<uint64, int32> Indices;

    /** The module that registered each desc, at the same index */
    TArray<FString> Modules;
};
