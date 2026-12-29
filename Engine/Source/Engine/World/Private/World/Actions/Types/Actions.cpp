#include "World/Actions/Types/Actions.h"

#include "World/Graphs/Types/GraphKindTypes.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"

TResult<void> FSpawnPrefabAction::Run(const FActionRun& Run) const
{
    const TResult<FTransform> Place = Run.FindPlace(Who, Offset);
    ENGINE_RETURN_IF_ERROR(Place);
    const FEntity Entity = Run.FindEntity(Who);
    MWorld& World = *Entity.GetWorld();
    SPrefabLibrarySubsystem* const Prefabs = World.FindSubsystem<SPrefabLibrarySubsystem>();
    if (Prefabs == nullptr || !Prefab.IsValid())
    {
        return Prefabs == nullptr ? TResult<void>() : MakeError("It has no prefab to spawn.");
    }
    const TResult<FEntity> Made = Prefabs->Instantiate(World, Prefab, bAttached ? Entity : FEntity());
    ENGINE_RETURN_IF_ERROR(Made);
    Made->SetWorldPlace(Place->Location, Place->Rotation);
    return {};
}

void FSpawnPrefabAction::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Box;
    Out.Hue = EUIHue::Blue;
    Out.Subject = Who;
}

FString FSpawnPrefabAction::FindProblem() const
{
    return Prefab.IsValid() ? FString() : "has no prefab to spawn";
}

TResult<void> FSwitchAction::Run(const FActionRun& Run) const
{
    const FEntity Entity = Run.FindEntity(Who);
    if (!Entity.IsValid())
    {
        return MakeError("There is no entity called '{}'.", Who);
    }
    Entity.SetActive(bOn);
    return {};
}

void FSwitchAction::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Eye;
    Out.Hue = EUIHue::Cyan;
    Out.Subject = Who;
}
