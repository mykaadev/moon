#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "World/MEntity.h"

class MComponentRegistry;
class MPrefabLibrary;
class MWorld;

// Writing and reading the text of one object file: its header, its component tables and an
// instance's Overrides tables
//
//     const FString Text = FSceneText::WriteHeader(Entity, "") + FSceneText::WriteComponents(Entity, MEntity(), Types, "Components");
class FSceneText final
{
public: // Functions
    FSceneText() = delete;

    /** The [Object] table of Entity, naming Prefab for an instance's root */
    [[nodiscard]] static FString WriteHeader(MEntity Entity, FStringView Prefab);

    /** The component tables of Entity under Prefix, such as "Components": with a Base, only what differs from it. Components in registration order, then behaviors in entity order */
    [[nodiscard]] static FString WriteComponents(MEntity Entity, MEntity Base, const MComponentRegistry& Types, FStringView Prefix);

    /** The Overrides tables of the instance whose root is Root: what it changed on its other entities, by their path in its prefab */
    [[nodiscard]] static FString WriteOverrides(MEntity Root, FAssetId Prefab, const MComponentRegistry& Types, MPrefabLibrary& Prefabs);

    /** The Components and Overrides tables of Root, an instance's root whose prefab was missing when it was read: each value that Unread's text gives, with the root's own values as they are now */
    [[nodiscard]] static FString WriteUnreadInstance(MEntity Root, const struct FUnreadObjectComponent& Unread, const MComponentRegistry& Types);

    /** The Overrides tables in Unread's text of the entities that the instance whose root is Root does not have */
    [[nodiscard]] static FString WriteUnreadOverrides(MEntity Root, const struct FUnreadObjectComponent& Unread);

    /** Makes in World the entity that Object, the text of an object file, describes, with its components and overrides. What its missing prefab keeps from being read stays with it as text. OutParent gets the id of its parent, or empty */
    [[nodiscard]] static TResult<MEntity> ReadObject(MWorld& World, const MComponentRegistry& Types, FStringView Object, MPrefabLibrary* Prefabs, FString& OutParent);

private:
    /** What an instance's Overrides table holds of Entity besides its components, as Entity is now */
    [[nodiscard]] static struct FSceneOverrideHeader MakeOverrideHeader(MEntity Entity);

    /** Makes the entity of an object whose header is Header and whose id is Id: a whole instance when it names a prefab that can be made, which sets bOutInstance */
    [[nodiscard]] static MEntity MakeEntity(MWorld& World, const struct FSceneObjectHeader& Header, FEntityId Id, MPrefabLibrary* Prefabs, bool& bOutInstance);

    /** Reads the component tables under Prefix of Object into Entity, adding the components it does not have */
    [[nodiscard]] static TResult<void> ReadComponents(MEntity Entity, const MComponentRegistry& Types, FStringView Object, FStringView Prefix);

    /** The values of Object, an instance of Struct, that Kept gives and Written, what is written already, does not, one "Key = value" line each with the key after Prefix */
    [[nodiscard]] static FString WriteKeptValues(const struct FStructInfo& Struct, const void* Object, const class FTomlNode& Kept, const class FTomlNode& Written, FStringView Prefix);

    /** The values of Table as one "Key = value" line each, the tables inside it as keys with dots, each key after Prefix; the table Skip is left out */
    [[nodiscard]] static FString WriteTableValues(const class FTomlNode& Table, FStringView Prefix, FStringView Skip = "");

    /** One value of a document as TOML, a table as an inline one */
    [[nodiscard]] static FString WriteNode(const class FTomlNode& Node);

    /** The entity at Path of the instance whose root is Root, or an invalid handle */
    [[nodiscard]] static MEntity FindMember(MEntity Root, FStringView Path);

    /** Reads the Overrides tables of Object into the entities of the instance whose root is Root; with an entity that the instance does not have, Object stays with the root */
    [[nodiscard]] static TResult<void> ReadOverrides(MEntity Root, const MComponentRegistry& Types, FStringView Object);
};
