#pragma once

#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"

// The commands that change a world's entities, all undoable through its transactions
class LWorldCommandsLibrary final
{
public: // Functions
    LWorldCommandsLibrary() = delete;

    /** Registers the commands in Commands */
    static void Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context);

    /** The entity that Reference names in World: a name, "#" and a number, or its id */
    [[nodiscard]] static TResult<FEntity> FindEntity(MWorld& World, FStringView Reference);

    /** FindEntity of each of References, for one walk over the names of World */
    [[nodiscard]] static TArray<TResult<FEntity>> FindEntities(MWorld& World, TArrayView<const FStringView> References);

    /** The entity of World that Result is about, or an invalid handle when it is about none */
    [[nodiscard]] static FEntity GetResultEntity(MWorld& World, const FCommandResult& Result);

    /** How commands name Entity, also in a list: its name, or "#" and its number when the name would not lead back to it */
    [[nodiscard]] static FString GetReference(FEntity Entity);

    /** GetReference of each of Entities, which are all in one world, for one walk over the names of that world */
    [[nodiscard]] static TArray<FString> GetReferences(TArrayView<const FEntity> Entities);

    /** Why Name cannot be an entity's name */
    [[nodiscard]] static TResult<void> CheckName(FStringView Name);

    /** Base if no entity in World has that name, else Base with the first free number */
    [[nodiscard]] static FString MakeUniqueName(MWorld& World, FStringView Base);

    /** Base if IsTaken allows it, else Base, Separator and the first free number */
    [[nodiscard]] static FString FindFreeName(
        FStringView Base, char Separator, const TFunction<bool(FStringView)>& IsTaken);

    /** Gives Entity a free name close to its own, which its own name does not count against */
    static void GiveFreeName(FEntity Entity);

    /** Why the value of Property in Value, at Path, cannot be kept */
    [[nodiscard]] static TResult<void> CheckLimits(const FPropertyInfo& Property, const void* Value, FStringView Path);

    /** The entity that --Input names in World, or the one GetSelection gives without it */
    [[nodiscard]] static TResult<FEntity> GetEntity(MWorld& World, const FCommandArguments& Arguments,
        const TFunction<FEntity()>& GetSelection, FStringView Input = "entity");

    /** The entity that --Input names in World, or none without it */
    [[nodiscard]] static TResult<FEntity> GetOptionalEntity(
        MWorld& World, const FCommandArguments& Arguments, FStringView Input);

    /** The --location input, such as [100, 0, 0], or where GetNewLocation puts new things without it */
    [[nodiscard]] static TResult<FVector> ReadLocation(
        const FCommandArguments& Arguments, const TFunction<FVector()>& GetNewLocation);

    /** Records Made, or every entity of its instance, as made in Transactions; Prefabs finds those without a search through the world */
    static int32 RecordCreated(MTransactions& Transactions, FEntity Made, class SPrefabLibrarySubsystem* Prefabs = nullptr);

    /** Hands Entity to OnSelect, when the tool gave one */
    static void Select(const TFunction<void(FEntity)>& OnSelect, FEntity Entity);

    /** Adds Root, then every authored entity under it, to List, each once */
    static void AddHierarchy(FEntity Root, TArray<FEntity>& List);

    /** What copied values start with, before the name of their component */
    static constexpr FStringView ValuesHeader = "# Moon values of ";

    /** The component whose values a clipboard text holds, such as CSpriteComponent; empty without */
    [[nodiscard]] static FString GetCopiedComponent(FStringView Text);

    /** The --entity input that most commands take */
    [[nodiscard]] static FCommandInput GetEntityInput();

    /** The --entities input of the commands that take several */
    [[nodiscard]] static FCommandInput GetEntitiesInput();

private: // Functions
    /** The first entity of World with each of Names, as MWorld::FindEntity finds it; an invalid handle for a name that none has */
    [[nodiscard]] static TMap<FStringView, FEntity> FindFirsts(MWorld& World, TArrayView<const FStringView> Names);

    /** The entity that Reference names in World, when First is the first entity of World with that name */
    [[nodiscard]] static TResult<FEntity> ReadReference(MWorld& World, FStringView Reference, FEntity First);

    /** The reference of Entity, when First is the first entity of its world with its name */
    [[nodiscard]] static FString MakeReference(FEntity Entity, FEntity First);
};
