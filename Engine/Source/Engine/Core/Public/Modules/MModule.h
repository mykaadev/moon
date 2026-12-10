#pragma once

#include "CoreMinimal.h"

// The startup code of a module. A module that registers descs, types or services has one class
// derived from MModule, in its Private/M<Module>Module.cpp, declared there with IMPLEMENT_MODULE.
// The build finds that file, and each program makes one of every module it links, in dependency
// order: a module registers and starts after the modules it depends on, and shuts down before
// them. Nothing else names the module
//
//     // Physics2D/Private/MPhysics2DModule.cpp
//     class MPhysics2DModule final : public MModule
//     {
//     public: // Functions
//         void RegisterTypes(MComponentRegistry& Types) override { MPhysics2D::RegisterComponents(Types); }
//         void Startup(const FModuleContext& Context) override { MPhysics2D::RegisterSubsystem(Context.Types, &Context.Jobs, Context.Debug); }
//     };
//
//     IMPLEMENT_MODULE(MPhysics2DModule)
class MModule
{
public: // Functions
    /** Makes one of each module linked into the program that has startup code, in dependency order. The build writes it for each program */
    [[nodiscard]] static TArray<TUniquePtr<MModule>> CreateLinked();

    /**
     * Calls Register on each of Modules, in their order, then checks the registries and freezes them; every program
     * calls it once, the command-line tool and tests too, before anything reads the registries
     */
    static void RegisterAll(const TArray<TUniquePtr<MModule>>& Modules, class MRegistries& Registries);

    /** Registers the types of each of Modules with Types, in their order; a tool that makes worlds without an application passes CreateLinked() */
    static void RegisterAllTypes(const TArray<TUniquePtr<MModule>>& Modules, class MComponentRegistry& Types);

    /** Starts each of Modules with Context, in their order, and logs their names */
    static void StartupAll(const TArray<TUniquePtr<MModule>>& Modules, const struct FModuleContext& Context);

    /** Shuts each of Modules down, in reverse order, and destroys them */
    static void ShutdownAll(TArray<TUniquePtr<MModule>>& Modules);

    /** Destroys the module */
    virtual ~MModule() = default;

    /** Adds the module's descs to Registries, found by type; it makes nothing and calls no service */
    virtual void Register(class MRegistries& /*Registries*/) {}

    /** Registers the module's components, behaviors, scene settings and data structs. Every program calls it, tools without a window too, before any scene loads */
    virtual void RegisterTypes(class MComponentRegistry& /*Types*/) {}

    /** Starts the module once the application's services exist, such as by registering its scene subsystems or adding session subsystems */
    virtual void Startup(const struct FModuleContext& /*Context*/) {}

    /**
     * Adds the module's commands to Commands, which the editor's palette, console and command files run; a command
     * with Menus also shows in those menus. The editor and the command-line tool call it, after their own commands
     */
    virtual void RegisterCommands(class MCommands& /*Commands*/) {}

    /** Stops the module, after the last world has ended and before the application's services go */
    virtual void Shutdown() {}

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
//     IMPLEMENT_MODULE(MPhysics2DModule)
#define IMPLEMENT_MODULE(ModuleClass) \
    TUniquePtr<MModule> ENGINE_MODULE_FACTORY(ENGINE_MODULE_NAME)() { return MakeUnique<ModuleClass>(); }
