#include "Core/Modules/Registries/MRegistry.h"

#include "Core/Modules/Objects/MRegistries.h"

void MRegistry::CheckRegister(FName Key, const FName* FoundKey, [[maybe_unused]] FStringView FoundModule) const
{
    ENGINE_CHECKF(Registries == nullptr || bRegistersAfterFreeze || !Registries->IsFrozen(),
        "The module '{}' registers '{}' after the registries froze. Register it in the module's Register.", GetRegisteringModule(),
        Key.GetText());
    ENGINE_CHECKF(FoundKey == nullptr || !FoundKey->GetText().Equals(Key.GetText(), ECaseSensitivity::Insensitive),
        "The module '{}' registers '{}', which the module '{}' registered already. Give one of them another name.",
        GetRegisteringModule(), Key.GetText(), FoundModule);
    ENGINE_CHECKF(FoundKey == nullptr, "The names '{}' (module '{}') and '{}' (module '{}') have the same hash. Rename one of them.",
        Key.GetText(), GetRegisteringModule(), FoundKey->GetText(), FoundModule);
}

FStringView MRegistry::GetRegisteringModule() const
{
    return Registries != nullptr ? Registries->GetRegisteringModule() : FStringView();
}
