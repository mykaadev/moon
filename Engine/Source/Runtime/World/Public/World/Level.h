#pragma once

#include "CoreMinimal.h"
#include "World/World.h"

// Levels on disk. A level is a folder: the level file, which is the asset that names the
// level, and one file per authored entity in its Objects folder, named by the entity's id:
//
//     Content/Levels/Arena/Arena.level
//     Content/Levels/Arena/Objects/ea3b9f24-4ea5-42b4-83fe-a34c820cba11.toml
//
// An object file holds the entity's id, name, parent and Outliner folder, then each
// registered component's values that differ from the defaults, as property text:
//
//     [Object]
//     Id = "ea3b9f24-4ea5-42b4-83fe-a34c820cba11"
//     Name = "Rock"
//     Format = 1
//     Parent = "5c1e02aa-9a1f-4c55-8f7e-0d2b6b1aa9f0"
//
//     [Components.Transform]
//     Local.Location = [0.0, 120.0, 0.0]
//
//     [Components.Sprite]
//
// A component is named by its type without the F and the word Component, so FSpriteComponent
// is Sprite. A component with only default values still has its table, which says the entity
// has it. Writing the same entity always gives the same text
//
//     TResult<int32> Loaded = FLevel::Load(World, Application.GetComponentTypes(), LevelFile);
class FLevel final
{
public: // Functions
    FLevel() = delete;

    /** The Objects folder of the level whose file is LevelFile */
    [[nodiscard]] static FString GetObjectsDirectory(FStringView LevelFile);

    /** The file of the object with Id in the level LevelFile */
    [[nodiscard]] static FString GetObjectFile(FStringView LevelFile, FEntityId Id);

    /** True for a file that is an object of a level: a .toml file in an Objects folder beside a .level file */
    [[nodiscard]] static bool IsObjectFile(FStringView Path);

    /** The text of a new level file */
    [[nodiscard]] static FString MakeLevelFileText();

    /** The name a component's table has in object files, such as "Sprite" for FSpriteComponent */
    [[nodiscard]] static FString GetComponentKey(const struct FStructInfo& Struct);

    /** The object file of Entity, an entity with a lasting id */
    [[nodiscard]] static FString WriteObject(FEntity Entity, const class MComponentRegistry& Types);

    /**
     * Makes in World the entities that Objects, texts of object files, describe, then gives them
     * their parents, which may be among them or already in World. A component that no
     * registered type has is skipped with a warning. Fails on a text that is not an object,
     * or an id that World already has. Returns the entities, in the order of Objects
     */
    static TResult<TArray<FEntity>> ReadObjects(MWorld& World, const class MComponentRegistry& Types, TArrayView<const FString> Objects);

    /** The texts of the object files of the level LevelFile, sorted by file name. Fails when the level file is missing */
    [[nodiscard]] static TResult<TArray<FString>> ReadObjectFiles(FStringView LevelFile);

    /** Adds the entities of the level LevelFile to World. Returns how many */
    static TResult<int32> Load(MWorld& World, const class MComponentRegistry& Types, FStringView LevelFile);

    /** The entity of World that holds the level's settings, or an invalid handle */
    [[nodiscard]] static FEntity FindSettings(MWorld& World);

    /** The version of the object file format that this engine writes */
    static constexpr int32 FileFormat = 1;

    /** The extension of level files, without the dot */
    static constexpr FStringView FileExtension = "level";

    /** The extension of object files, without the dot */
    static constexpr FStringView ObjectExtension = "toml";
};
