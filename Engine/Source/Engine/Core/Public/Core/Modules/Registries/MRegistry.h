#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

// The base of a module-filled registry: no registration after freeze, no duplicate keys
class MRegistry
{
public: // Functions
    /** Destructor */
    virtual ~MRegistry() = default;

    /** Checks after all modules register that each desc names only registered things */
    virtual void Validate(const class MRegistries& /*Registries*/) const {}

protected:
    /** Checks that a desc with Key may be added now */
    void CheckRegister(FName Key, const FName* FoundKey, FStringView FoundModule) const;

    /** The module whose Register runs now, to keep with each desc */
    [[nodiscard]] FStringView GetRegisteringModule() const;

protected: // Variables
    /** Whether descs may still be added after the registries froze */
    bool bRegistersAfterFreeze = false;

private:
    /** Sets Registries, the owner, when it makes the registry */
    friend class MRegistries;

private: // Variables
    /** The registries that own this one, which know the module registering now and whether they froze */
    const class MRegistries* Registries = nullptr;
};
