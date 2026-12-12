#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

// The base of a registry that modules fill in their Register hook. Each registry keeps descs
// by key and checks a new one the same way: no registration once the registries froze, and no
// key twice. A duplicate names both modules
//
//     void MCommands::Register(FCommandDesc Command)
//     {
//         const FName Key = FName::FromRuntime(Command.Id);
//         const int32* const Found = Indices.Find(Key.GetTypeHash());
//         ...
//         CheckRegister(Key, &FoundKey, Modules[*Found]);
//     }
class MRegistry
{
public: // Functions
    /** Destructor */
    virtual ~MRegistry() = default;

    /** Checks, once every module registered, that each desc names only registered things; a check failure names the desc */
    virtual void Validate(const class MRegistries& /*Registries*/) const {}

protected:
    /**
     * Checks that a desc with Key may be added now: the registries are not frozen, and FoundKey, the key of the
     * desc already kept under Key's hash, is null. FoundModule is the module that added that desc
     */
    void CheckRegister(FName Key, const FName* FoundKey, FStringView FoundModule) const;

    /** The module whose Register runs now, to keep with each desc; empty outside the modules' Register calls */
    [[nodiscard]] FStringView GetRegisteringModule() const;

    /** The registries that own this one, where a desc may add the descs it brings to other registries; null for a
     *  registry made on its own */
    [[nodiscard]] class MRegistries* GetRegistries() const { return Registries; }

protected: // Variables
    /** Whether descs may still be added after the registries froze, as the tools add theirs once they start */
    bool bRegistersAfterFreeze = false;

private:
    /** Sets Registries, the owner, when it makes the registry */
    friend class MRegistries;

private: // Variables
    /** The registries that own this one, which know the module registering now and whether they froze */
    class MRegistries* Registries = nullptr;
};
