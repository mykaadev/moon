#include "Modules/MModule.h"

static constexpr FLogCategory LogModules{"Modules"};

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
