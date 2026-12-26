#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Registries/MRegistry.h"

// The program's registries, one per type, found by type
class MRegistries final
{
public: // Functions
    /** Makes the registries Core owns: the commands, the settings and the kinds */
    MRegistries();

    /** Destroys every registry */
    ~MRegistries();

    MRegistries(const MRegistries&) = delete;
    MRegistries& operator=(const MRegistries&) = delete;

    /** Makes the registry RegistryType, or keeps the one already made */
    template <typename RegistryType>
        requires TIsDerivedFrom<RegistryType, MRegistry>
    RegistryType& AddRegistry()
    {
        if (RegistryType* Found = static_cast<RegistryType*>(FindRegistry(&RegistryTypeKey<RegistryType>)))
        {
            return *Found;
        }
        ENGINE_CHECKF(!bFrozen, "A registry is made after the registries froze. Make it in its module's Register.");
        TUniquePtr<RegistryType> Registry = MakeUnique<RegistryType>();
        RegistryType& Result = *Registry;
        Registry->Registries = this;
        FEntry Entry;
        Entry.Key = &RegistryTypeKey<RegistryType>;
        Entry.Registry = MoveTemp(Registry);
        Entries.Add(MoveTemp(Entry));
        return Result;
    }

    /** The registry RegistryType; a check failure when no linked module made it */
    template <typename RegistryType>
        requires TIsDerivedFrom<RegistryType, MRegistry>
    [[nodiscard]] RegistryType& GetRegistry()
    {
        MRegistry* Found = FindRegistry(&RegistryTypeKey<RegistryType>);
        ENGINE_CHECKF(Found != nullptr, "A registry is used that no linked module made. Link the module that owns it.");
        return *static_cast<RegistryType*>(Found);
    }

    /** The registry RegistryType, to read; a check failure when no linked module made it */
    template <typename RegistryType>
        requires TIsDerivedFrom<RegistryType, MRegistry>
    [[nodiscard]] const RegistryType& GetRegistry() const
    {
        return const_cast<MRegistries*>(this)->GetRegistry<RegistryType>();
    }

    /** Checks every registry's descs, then freezes them all */
    void ValidateAndFreeze();

    /** Whether the registries froze */
    [[nodiscard]] bool IsFrozen() const { return bFrozen; }

    /** The module whose Register runs now; "Program" after the freeze; empty before */
    [[nodiscard]] FStringView GetRegisteringModule() const { return RegisteringModule; }

private:
    /** Sets the module registering now, around each module's Register */
    friend class MModule;

    /** One registry and the key of its type */
    struct FEntry final
    {
        /** The address that stands for the registry's type */
        const void* Key = nullptr;

        /** The registry */
        TUniquePtr<MRegistry> Registry;
    };

    /** The registry whose type Key stands for, or null */
    [[nodiscard]] MRegistry* FindRegistry(const void* Key) const;

    /** A variable whose address stands for RegistryType */
    template <typename RegistryType>
    static constexpr char RegistryTypeKey = 0;

private: // Variables
    /** Every registry, in the order modules made them */
    TArray<FEntry> Entries;

    /** The module whose Register runs now, or "Program" after the freeze */
    FString RegisteringModule;

    /** Whether the registries froze */
    bool bFrozen = false;
};
