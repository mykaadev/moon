#include "Core/Modules/Objects/MModule.h"

#include "Core/Modules/Objects/MRegistries.h"

static constexpr FLogCategory LogModules = FLogCategory("Modules");

void MModule::RegisterAll(const TArray<TUniquePtr<MModule>>& Modules, MRegistries& Registries)
{
    TArray<FString> Names;
    for (const TUniquePtr<MModule>& Module : Modules)
    {
        Registries.RegisteringModule = Module->GetName();
        if (Module->RegisterTypes != nullptr)
        {
            Module->RegisterTypes(Registries);
        }
        Module->Register(Registries);
        Names.Add(Module->GetName());
    }
    Registries.RegisteringModule.Clear();
    Registries.ValidateAndFreeze();
    LLogLibrary::Info(LogModules, "Registered the modules: {}.", FString::Join(Names, ", "));
}
