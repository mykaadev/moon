#pragma once

#include "CoreMinimal.h"
#include "Modules/MRegistry.h"

#include <concepts>

// The registries of a program, one of each kind, found by type. The module that owns a kind
// of registry makes it with Add at the start of its Register; every module after it adds descs
// through Get. Once every module registered, the registries are checked and frozen, so a desc
// never moves and any thread may read them
//
//     void Register(MRegistries& Registries) override
//     {
//         Registries.Get<MCommands>().Register({.Name = FAudioNames::Mute, ...});
//     }
class MRegistries final
{
public: // Functions
    /** Makes the registries Core owns, such as the commands */
    MRegistries();

    /** Destroys every registry */
    ~MRegistries();

    MRegistries(const MRegistries&) = delete;
    MRegistries& operator=(const MRegistries&) = delete;

    /** Makes the registry RegistryType, or keeps the one already made; the module that owns the registry calls it */
    template <std::derived_from<MRegistry> RegistryType>
    RegistryType& Add()
    {
        if (RegistryType* Found = static_cast<RegistryType*>(FindRegistry(&RegistryTypeKey<RegistryType>)))
        {
            return *Found;
        }
        ENGINE_CHECKF(!bFrozen, "A registry is made after the registries froze. Make it in its module's Register.");
        TUniquePtr<RegistryType> Registry = MakeUnique<RegistryType>();
        RegistryType& Result = *Registry;
        Registry->Registries = this;
        Entries.Add({.Key = &RegistryTypeKey<RegistryType>, .Registry = MoveTemp(Registry)});
        return Result;
    }

    /** The registry RegistryType; a check failure when no linked module made it */
    template <std::derived_from<MRegistry> RegistryType>
    [[nodiscard]] RegistryType& Get()
    {
        MRegistry* Found = FindRegistry(&RegistryTypeKey<RegistryType>);
        ENGINE_CHECKF(Found != nullptr, "A registry is used that no linked module made. Link the module that owns it.");
        return *static_cast<RegistryType*>(Found);
    }

    /** The registry RegistryType, to read; a check failure when no linked module made it */
    template <std::derived_from<MRegistry> RegistryType>
    [[nodiscard]] const RegistryType& Get() const
    {
        return const_cast<MRegistries*>(this)->Get<RegistryType>();
    }

    /** Checks every registry's descs, then freezes them all: a later Register or Add is a check failure */
    void ValidateAndFreeze();

    /** Whether the registries froze */
    [[nodiscard]] bool IsFrozen() const { return bFrozen; }

    /** The module whose Register runs now; empty outside the modules' Register calls */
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

    /** The module whose Register runs now */
    FString RegisteringModule;

    /** Whether the registries froze */
    bool bFrozen = false;
};
