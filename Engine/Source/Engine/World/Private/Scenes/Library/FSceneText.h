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

    /** The tables of Entity's components under Prefix, such as "Components": with a Base, only what differs from it, and none for a component that differs in nothing. Components come in registration order, then behaviors in the entity's order, which loading keeps */
    [[nodiscard]] static FString WriteComponents(MEntity Entity, MEntity Base, const MComponentRegistry& Types, FStringView Prefix);

    /** The Overrides tables of the instance whose root is Root: what it changed on its other entities, by their path in its prefab */
    [[nodiscard]] static FString WriteOverrides(MEntity Root, FAssetId Prefab, const MComponentRegistry& Types, MPrefabLibrary& Prefabs);

    /** Makes in World the entity that Object, the text of an object file, describes, with its components and overrides. OutParent gets the id of its parent, or empty */
    [[nodiscard]] static TResult<MEntity> ReadObject(MWorld& World, const MComponentRegistry& Types, FStringView Object, MPrefabLibrary* Prefabs, FString& OutParent);

    /** Object without the Parent line of its header */
    [[nodiscard]] static FString RemoveParent(FStringView Object);

    /** The parent id that the header of Object names, or nothing */
    [[nodiscard]] static TOptional<FEntityId> ReadParent(FStringView Object);

private:
    /** Makes the entity of an object whose header is Header and whose id is Id: a whole instance when it names a prefab that can be made, which sets bOutInstance */
    [[nodiscard]] static MEntity MakeEntity(MWorld& World, const struct FSceneObjectHeader& Header, FEntityId Id, MPrefabLibrary* Prefabs, bool& bOutInstance);

    /** Reads the component tables under Prefix of Object into Entity, adding the components it does not have */
    [[nodiscard]] static TResult<void> ReadComponents(MEntity Entity, const MComponentRegistry& Types, FStringView Object, FStringView Prefix);

    /** Reads the Overrides tables of Object into the entities of the instance whose root is Root */
    [[nodiscard]] static TResult<void> ReadOverrides(MEntity Root, const MComponentRegistry& Types, FStringView Object);
};
