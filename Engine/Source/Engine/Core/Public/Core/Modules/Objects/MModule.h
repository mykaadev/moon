#pragma once

#include "Core/CoreMinimal.h"

// The Content folder of a module, whose assets a project that links the module can use
struct FModuleContent final
{
    /** The module's name, which the paths of its assets start with, such as Blockout/Shapes/Box */
    FString Module;

    /** The folder; a path without a drive or root, as in Shipping builds, is next to the executable */
    FString Directory;
};

// A module's startup code, one MModule class declared with IMPLEMENT_MODULE
class MModule
{
public: // Functions
    /** Makes one of each linked module with startup code or found types, in dependency order */
    [[nodiscard]] static TArray<TUniquePtr<MModule>> CreateLinked();

    /** The Content folders of the linked modules in dependency order */
    [[nodiscard]] static TArray<FModuleContent> GetContentFolders();

    /** Registers each module in order, then checks and freezes the registries */
    static void RegisterAll(const TArray<TUniquePtr<MModule>>& Modules, class MRegistries& Registries);

    /** Destroys the module */
    virtual ~MModule() = default;

    /** Adds the module's descs to Registries */
    virtual void Register(class MRegistries& /*Registries*/) {}

    /** The module's name, which is also the name of its folder and of its rule */
    [[nodiscard]] const FString& GetName() const { return Name; }

private: // Variables
    /** The module's name, which CreateLinked sets */
    FString Name;

    /** Registers the components and behaviors that the module's headers define; the build writes it, CreateLinked sets it */
    void (*RegisterTypes)(class MRegistries& Registries) = nullptr;
};

// The name of the function that makes the module Name
#define ENGINE_MODULE_FACTORY(Name) ENGINE_MODULE_FACTORY_NAME(Name)
#define ENGINE_MODULE_FACTORY_NAME(Name) CreateModule##Name

// Declares ModuleClass as the startup code of the module being compiled; use once per module
#define IMPLEMENT_MODULE(ModuleClass) \
    TUniquePtr<MModule> ENGINE_MODULE_FACTORY(ENGINE_MODULE_NAME)() { return MakeUnique<ModuleClass>(); }
