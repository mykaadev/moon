#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Registries/MRegistry.h"

// A registry of descs found by their FName member Key; a duplicate key stops registration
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
        const int32 Index = FindIndex(DescKey.GetTypeHash());
        return Index != IndexNone ? &Descs[Index] : nullptr;
    }

    /** The place in GetAll of the desc whose key has the hash KeyHash, or IndexNone */
    [[nodiscard]] int32 FindIndex(uint64 KeyHash) const
    {
        const int32* const Found = Indices.Find(KeyHash);
        return Found != nullptr ? *Found : IndexNone;
    }

    /** Every registered desc, in registration order */
    [[nodiscard]] const TArray<DescType>& GetAll() const { return Descs; }

protected: // Functions
    /** The desc at Index of GetAll, for a registry that lets modules change it. Its key must stay */
    [[nodiscard]] DescType& EditDesc(int32 Index) { return Descs[Index]; }

private: // Variables
    /** The registered descs */
    TArray<DescType> Descs;

    /** The index of each desc in Descs, by its key's hash */
    TMap<uint64, int32> Indices;

    /** The module that registered each desc, at the same index */
    TArray<FString> Modules;
};
