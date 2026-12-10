#pragma once

#include "Assets/AssetsTypes.h"
#include "CoreMinimal.h"
#include "Transactions/TransactionsTypes.h"
#include "World/MEntity.h"

// One input that a command takes, for help, the palette and checks
struct FCommandInput final
{
    /** The name typed after --, such as "entity" */
    FString Name;

    /** The kind of value, in words people read, such as "text", "vector" or "entity" */
    FString Type;

    /** True when the command fails without it */
    bool bRequired = false;

    /** One line about it, such as what it means when left out */
    FString Description{};
};

// One --name=value given to a command
struct FCommandArgument final
{
    /** The name, without the dashes */
    FString Name;

    /** The value, which may be empty */
    FString Value;
};

// What a command gives back
struct FCommandResult final
{
    /** One line for people, such as "Created 'Rock'" */
    FString Message{};

    /** The entity that the command made or changed, when it is about one */
    MEntity Entity{};

    /** The asset that the command made, when it made one */
    FAssetId Asset{};
};

// One run of a command, as the report of a command file lists it
struct FCommandRecord final
{
    /** When it ran, in seconds on the trace clock (FTrace::Now) */
    double Time = 0.0;

    /** Who ran it */
    EChangeSource Source = EChangeSource::Editor;

    /** The command line, such as "entity.rename --name=Hero" */
    FString Line{};

    /** What it said: its message, or the error */
    FString Result{};

    /** False when it failed */
    bool bSucceeded = true;
};

// A command: something a person, the console or a tool can do by its id, with typed
// inputs. Commands that change the document are undoable: they run inside a transaction
struct FCommandDesc final
{
    /** The id, an area and a verb, such as "entity.create" */
    FString Id;

    /** The name for people, such as "Create Entity" */
    FString Title;

    /** The group in the palette, such as "Entity" */
    FString Category;

    /** One or two sentences about what it does */
    FString Description;

    /** The keys that run it, such as "Ctrl Shift N", or empty */
    FString Shortcut{};

    /** The inputs it takes */
    TArray<FCommandInput> Inputs{};

    /** True when it changes the document, so it lands in the undo history */
    bool bUndoable = false;

    /** True when it removes things, such as entities */
    bool bDestructive = false;

    /** False while the command cannot run, such as Undo with nothing to undo. Null: it always can */
    TFunction<bool()> CanRun{};

    /** Does the work. Inputs are checked before it is called; it checks their values */
    TFunction<TResult<FCommandResult>(const class MCommandArguments& Arguments)> Run{};

    /**
     * The menus that also show it, by their extension point, such as "Outliner.Context" or "MainMenu.Entity". A menu
     * fills the inputs it knows, such as entity, and marks the item as added
     */
    TArray<FString> Menus{};
};

// What the world's commands need from the tool that runs them. Every function may be null
struct FWorldCommandContext final
{
    /** The component types that commands can add, remove and set */
    const class MComponentRegistry* Types = nullptr;

    /** The project's prefabs, so an instance keeps its prefab's components; may be null */
    class MPrefabLibrary* Prefabs = nullptr;

    /** Reads meshes, for mesh.addparts; may be null, and then that command fails */
    class MAssetLoader* Meshes = nullptr;

    /** False while the world must not change, such as while a game plays. Null: it always can */
    TFunction<bool()> CanEdit{};

    /** The entity that commands use when --entity is left out, such as the selected one */
    TFunction<MEntity()> GetSelection{};

    /** The entities that commands which take --entities use when it is left out, such as every selected one. Null: the
     *  one GetSelection gives */
    TFunction<TArray<MEntity>()> GetSelectedEntities{};

    /** Told about the entity that a command made, or an invalid one after a deletion */
    TFunction<void(MEntity)> Select{};

    /** Told about the entities that a command made together, such as copies of each selected entity, the last one
     *  primary. Null: Select with the last one */
    TFunction<void(TArrayView<const MEntity>)> SelectMany{};

    /** Where entity.create puts an entity when --location is left out */
    TFunction<FVector()> GetNewLocation{};

    /** The system clipboard's text, for edit.paste. Null: commands keep their own clipboard */
    TFunction<FString()> GetClipboard{};

    /** Puts text on the system clipboard, for edit.copy. Null: commands keep their own clipboard */
    TFunction<void(FStringView)> SetClipboard{};
};

// A property that a path such as "Transform.Local.Location" names on an entity
struct FPropertyTarget final
{
    /** The component's type */
    const struct FComponentType* Component = nullptr;

    /** The struct that holds the property: the component, or a struct inside it; null when the property is an element
     *  of a list */
    const struct FStructInfo* Owner = nullptr;

    /** The property */
    const struct FPropertyInfo* Property = nullptr;

    /** The instance of Owner in the entity's component, or the element of a list, whose address the element's property
     *  gives as it is */
    void* Object = nullptr;
};

// One value that an entity of a prefab instance holds differently from its prefab
struct FPrefabOverride final
{
    /** The entity of the instance */
    MEntity Entity{};

    /** What differs: a property, such as "Sprite.Tint", or "Name" and "Active" for an entity inside the instance */
    FString Path{};

    /** The prefab's value, as text; empty when the prefab's entity does not have the component */
    FString PrefabValue{};

    /** The instance's value, as text */
    FString InstanceValue{};
};

// One place that points at an asset
struct FAssetReference final
{
    /** Where the reference is, such as "Content/Scenes/Arena › Ship" or "Project Settings" */
    FString Where;

    /** The field that holds it, such as "Sprite.Texture" */
    FString Field;

    /** The asset whose file holds it; invalid for an untitled scene and the project file */
    FAssetId Holder{};
};

// What the asset commands need from the tool that runs them
struct FAssetCommandContext final
{
    /** The project's assets */
    const class MAssetRegistry* Assets = nullptr;

    /** The open scene, whose entities count as they are now, unsaved changes included; may be null */
    const class MSceneDocument* Scene = nullptr;

    /** The registered components, to read the open scene's entities */
    const class MComponentRegistry* Types = nullptr;

    /** The project file, whose startup scene is a reference */
    FString ProjectFile;

    /** False while assets must not change, such as while a game plays. Null: they always can */
    TFunction<bool()> CanEdit{};

    /** Runs after files changed, so the registry can scan the content folder again */
    TFunction<void()> OnChanged{};
};

// What the prefab commands need from the tool that runs them
struct FPrefabCommandContext final
{
    /** The project's prefabs */
    class MPrefabLibrary* Prefabs = nullptr;

    /** The project's assets, where new prefabs go */
    const class MAssetRegistry* Assets = nullptr;

    /** The registered components */
    const class MComponentRegistry* Types = nullptr;

    /** False while the world must not change, such as while a game plays. Null: it always can */
    TFunction<bool()> CanEdit{};

    /** Runs after files changed, so the registry can scan the content folder again */
    TFunction<void()> OnChanged{};

    /** Told about the entity that a command placed */
    TFunction<void(MEntity)> Select{};

    /** Where prefab.place puts an instance when --location is left out */
    TFunction<FVector()> GetNewLocation{};
};
