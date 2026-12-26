#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

class MComponentRegistry;
class SPrefabLibrarySubsystem;
class MWorld;

// Writes and reads the text of one object file
class LSceneTextLibrary final
{
public: // Functions
    LSceneTextLibrary() = delete;

    /** The [Object] table of Entity, naming Prefab for an instance's root */
    [[nodiscard]] static FString WriteHeader(FEntity Entity, FStringView Prefab);

    /** The prefab that object text Object names for an instance's root; invalid without one */
    [[nodiscard]] static FAssetId GetPrefab(FStringView Object);

    /** The component tables of Entity under Prefix; with a Base, its prefab's values, only differences */
    [[nodiscard]] static FString WriteComponents(FEntity Entity, FEntity Base, const MComponentRegistry& Types, FStringView Prefix);

    /** The Overrides tables of the instance rooted at Root, by prefab path */
    [[nodiscard]] static FString WriteOverrides(FEntity Root, const MComponentRegistry& Types, SPrefabLibrarySubsystem& Prefabs, class MPrefabValues& Values);

    /** The Components and Overrides tables of Root, whose prefab was missing when read */
    [[nodiscard]] static FString WriteUnreadInstance(FEntity Root, const struct CUnreadObjectComponent& Unread, const MComponentRegistry& Types);

    /** The Overrides tables in Unread's text of the entities that the instance lacks */
    [[nodiscard]] static FString WriteUnreadOverrides(FEntity Root, const struct CUnreadObjectComponent& Unread);

    /** Makes in World the entity that object text Object describes */
    [[nodiscard]] static TResult<FEntity> ReadObject(MWorld& World, const MComponentRegistry& Types, FStringView Object, SPrefabLibrarySubsystem* Prefabs, FString& OutParent);

    /** The text in quotes after the first place of Start, such as "\nId = \"", in Object; empty without one */
    [[nodiscard]] static FString FindQuoted(FStringView Object, FStringView Start);

private:
    /** What an instance's Overrides table holds of Entity besides its components, as Entity is now */
    [[nodiscard]] static struct FSceneOverrideHeader MakeOverrideHeader(FEntity Entity);

    /** Makes the entity of an object with Header and Id; a whole instance if possible */
    [[nodiscard]] static FEntity MakeEntity(MWorld& World, const struct FSceneObjectHeader& Header, FEntityId Id, SPrefabLibrarySubsystem* Prefabs, bool& bOutInstance);

    /** Reads the tables of Components into Entity, adding missing ones; Name says which table it is in an error */
    [[nodiscard]] static TResult<void> ReadComponents(FEntity Entity, const MComponentRegistry& Types, const class FTomlNode& Components, FStringView Name);

    /** The values of Object that Kept gives and Written lacks, as "Key = value" lines */
    [[nodiscard]] static FString WriteKeptValues(const struct FStructInfo& Struct, const void* Object, const class FTomlNode& Kept, const class FTomlNode& Written, FStringView Prefix);

    /** The values of Table as "Key = value" lines, nested tables as dotted keys */
    [[nodiscard]] static FString WriteTableValues(const class FTomlNode& Table, FStringView Prefix, FStringView Skip = "");

    /** The entity at Path of the instance whose root is Root, or an invalid handle */
    [[nodiscard]] static FEntity FindMember(FEntity Root, FStringView Path);

    /** Reads the tables of Overrides into the instance rooted at Root, which keeps the whole text Object when an entity is missing */
    [[nodiscard]] static TResult<void> ReadOverrides(FEntity Root, const MComponentRegistry& Types, const class FTomlNode& Overrides, FStringView Object);
};
