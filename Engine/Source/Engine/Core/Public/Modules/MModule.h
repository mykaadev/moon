#pragma once

#include "CoreMinimal.h"

// The startup code of a module. A module that registers descs, types or services has one class
// derived from MModule, in its Private/M<Module>Module.cpp, declared there with IMPLEMENT_MODULE.
// The build finds that file, and each program makes one of every module it links, in dependency
// order: a module registers after the modules it depends on. Nothing else names the module.
// Register is the one hook a module fills
//
//     // Audio/Private/MAudioModule.cpp
//     class MAudioModule final : public MModule
//     {
//     public: // Functions
//         void Register(MRegistries& Registries) override { Registries.GetRegistry<MCommands>().Register({...}); }
//     };
//
//     IMPLEMENT_MODULE(MAudioModule)
class MModule
{
public: // Functions
    /** Makes one of each module linked into the program that has startup code, in dependency order. The build writes it for each program */
    [[nodiscard]] static TArray<TUniquePtr<MModule>> CreateLinked();

    /**
     * Calls Register on each of Modules, in their order, then checks the registries and freezes them; every program
     * calls it once, the command-line tool and tests too, before anything reads the registries. Logs the modules' names
     */
    static void RegisterAll(const TArray<TUniquePtr<MModule>>& Modules, class MRegistries& Registries);

    /** Destroys the module */
    virtual ~MModule() = default;

    /** Adds the module's descs, such as its commands and component types, to Registries, found by type; it makes only the registries it owns and calls no service */
    virtual void Register(class MRegistries& /*Registries*/) {}

    /** The module's name, as its engine_module line gives it */
    [[nodiscard]] const FString& GetName() const { return Name; }

private: // Variables
    /** The module's name, which CreateLinked sets */
    FString Name;
};

// The name of the function that makes the module Name. The build calls it ENGINE_MODULE_NAME
// while compiling the module's Private/M<Module>Module.cpp
#define ENGINE_MODULE_FACTORY(Name) ENGINE_MODULE_FACTORY_NAME(Name)
#define ENGINE_MODULE_FACTORY_NAME(Name) CreateModule##Name

// Declares ModuleClass as the startup code of the module being compiled. Put it once, in the
// module's Private/M<Module>Module.cpp:
//
//     IMPLEMENT_MODULE(MAudioModule)
#define IMPLEMENT_MODULE(ModuleClass) \
    TUniquePtr<MModule> ENGINE_MODULE_FACTORY(ENGINE_MODULE_NAME)() { return MakeUnique<ModuleClass>(); }
