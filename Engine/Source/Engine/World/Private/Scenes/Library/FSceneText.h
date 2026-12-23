#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "World/MEntity.h"

class MComponentRegistry;
class MPrefabLibrary;
class MWorld;

// Writes and reads the text of one object file
class FSceneText final
{
public: // Functions
    FSceneText() = delete;

    /** The [Object] table of Entity, naming Prefab for an instance's root */
    [[nodiscard]] static FString WriteHeader(MEntity Entity, FStringView Prefab);

    /** The prefab that object text Object names for an instance's root; invalid without one */
    [[nodiscard]] static FAssetId GetPrefab(FStringView Object);

    /** The component tables of Entity under Prefix; with a Base, its prefab's values, only differences */
    [[nodiscard]] static FString WriteComponents(MEntity Entity, MEntity Base, const MComponentRegistry& Types, FStringView Prefix);

    /** The Overrides tables of the instance rooted at Root, by prefab path */
    [[nodiscard]] static FString WriteOverrides(MEntity Root, const MComponentRegistry& Types, MPrefabLibrary& Prefabs, class MPrefabValues& Values);

    /** The Components and Overrides tables of Root, whose prefab was missing when read */
    [[nodiscard]] static FString WriteUnreadInstance(MEntity Root, const struct FUnreadObjectComponent& Unread, const MComponentRegistry& Types);

    /** The Overrides tables in Unread's text of the entities that the instance lacks */
    [[nodiscard]] static FString WriteUnreadOverrides(MEntity Root, const struct FUnreadObjectComponent& Unread);

    /** Makes in World the entity that object text Object describes */
    [[nodiscard]] static TResult<MEntity> ReadObject(MWorld& World, const MComponentRegistry& Types, FStringView Object, MPrefabLibrary* Prefabs, FString& OutParent);

    /** The text in quotes after the first place of Start, such as "\nId = \"", in Object; empty without one */
    [[nodiscard]] static FString FindQuoted(FStringView Object, FStringView Start);

private:
    /** What an instance's Overrides table holds of Entity besides its components, as Entity is now */
    [[nodiscard]] static struct FSceneOverrideHeader MakeOverrideHeader(MEntity Entity);

    /** Makes the entity of an object with Header and Id; a whole instance if possible */
    [[nodiscard]] static MEntity MakeEntity(MWorld& World, const struct FSceneObjectHeader& Header, FEntityId Id, MPrefabLibrary* Prefabs, bool& bOutInstance);

    /** Reads the tables of Components into Entity, adding missing ones; Name says which table it is in an error */
    [[nodiscard]] static TResult<void> ReadComponents(MEntity Entity, const MComponentRegistry& Types, const class FTomlNode& Components, FStringView Name);

    /** The values of Object that Kept gives and Written lacks, as "Key = value" lines */
    [[nodiscard]] static FString WriteKeptValues(const struct FStructInfo& Struct, const void* Object, const class FTomlNode& Kept, const class FTomlNode& Written, FStringView Prefix);

    /** The values of Table as "Key = value" lines, nested tables as dotted keys */
    [[nodiscard]] static FString WriteTableValues(const class FTomlNode& Table, FStringView Prefix, FStringView Skip = "");

    /** The entity at Path of the instance whose root is Root, or an invalid handle */
    [[nodiscard]] static MEntity FindMember(MEntity Root, FStringView Path);

    /** Reads the tables of Overrides into the instance rooted at Root, which keeps the whole text Object when an entity is missing */
    [[nodiscard]] static TResult<void> ReadOverrides(MEntity Root, const MComponentRegistry& Types, const class FTomlNode& Overrides, FStringView Object);
};
