#include "Modules/MModule.h"

#include "Modules/MRegistries.h"

static constexpr FLogCategory LogModules{"Modules"};

void MModule::RegisterAll(const TArray<TUniquePtr<MModule>>& Modules, MRegistries& Registries)
{
    for (const TUniquePtr<MModule>& Module : Modules)
    {
        Registries.RegisteringModule = Module->GetName();
        Module->Register(Registries);
    }
    Registries.RegisteringModule.Clear();
    Registries.ValidateAndFreeze();
}

void MModule::RegisterAllTypes(const TArray<TUniquePtr<MModule>>& Modules, MComponentRegistry& Types)
{
    for (const TUniquePtr<MModule>& Module : Modules)
    {
        Module->RegisterTypes(Types);
    }
}

void MModule::StartupAll(const TArray<TUniquePtr<MModule>>& Modules, const FModuleContext& Context)
{
    TArray<FString> Names;
    for (const TUniquePtr<MModule>& Module : Modules)
    {
        Module->Startup(Context);
        Names.Add(Module->GetName());
    }
    FLog::Info(LogModules, "Started the modules: {}.", FString::Join(Names, ", "));
}

void MModule::ShutdownAll(TArray<TUniquePtr<MModule>>& Modules)
{
    for (int32 Index = Modules.Num() - 1; Index >= 0; --Index)
    {
        Modules[Index]->Shutdown();
    }
    Modules.Clear();
}
