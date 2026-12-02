#include "Scenes/Library/FSceneProblems.h"

#include "Assets/MAssetRegistry.h"
#include "Reflection/Library/FReflection.h"
#include "Components/MComponentRegistry.h"
#include "Components/Data/Components.h"
#include "World/FEntityRef.h"
#include "Commands/Library/FWorldCommands.h"

TArray<FSceneProblem> FSceneProblems::Find(MWorld& World, const MComponentRegistry& Types, const MAssetRegistry& Assets)
{
    TArray<FSceneProblem> Problems;
    World.Each<FNameComponent>(
        [&](MEntity Entity, FNameComponent&)
        {
            for (const FComponentType& Type : Types.GetTypes())
            {
                if (const void* const Component = Type.Find(Entity))
                {
                    FindInProperties(Entity, *Type.Struct, Component, Type.Struct->DisplayName, Assets, Problems);
                }
            }
            if (Entity.Has<FSpriteComponent>() && !Entity.Has<FTransformComponent>())
            {
                Problems.Add({
                    .Entity = Entity,
                    .Path = "Sprite",
                    .Message = "has a sprite but no transform, so it is never drawn.",
                    .FixLabel = "Add Transform",
                    .FixLine = FString::Format("component.add --entity={} --component=Transform", FWorldCommands::GetReference(Entity)),
                });
            }
        });
    return Problems;
}

void FSceneProblems::FindInProperties(MEntity Entity, const FStructInfo& Struct, const void* Object, FStringView Prefix, const MAssetRegistry& Assets, TArray<FSceneProblem>& Problems)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        const void* const Value = Property.GetAddress(const_cast<void*>(Object));
        const FString Path = FString::Format("{}.{}", Prefix, Property.Name);
        if (Property.Kind == EPropertyKind::Struct)
        {
            FindInProperties(Entity, *Property.Struct, Value, Path, Assets, Problems);
            continue;
        }

        // A reference that points at nothing: the fix sets it back to its default, which points at nothing on purpose
        FString Message;
        if (Property.Kind == EPropertyKind::AssetId && Property.ToText != nullptr)
        {
            const FString Id = Property.ToText(Value);
            const TOptional<FAssetId> Asset = FAssetId::Parse(Id);
            if (Asset.IsSet() && Asset->IsValid() && Assets.Find(Asset.GetValue()) == nullptr)
            {
                Message = FString::Format("points at the asset {}, which no longer exists.", Id);
            }
        }
        else if (Property.Kind == EPropertyKind::EntityRef)
        {
            const FEntityRef& Reference = *static_cast<const FEntityRef*>(Value);
            if (Reference.IsSet() && !Reference.Resolve(*Entity.GetWorld()).IsValid())
            {
                Message = FString::Format("points at the entity {}, which is not in the scene.", Reference.Id.ToString());
            }
        }
        if (!Message.IsEmpty())
        {
            Problems.Add({
                .Entity = Entity,
                .Path = Path,
                .Message = Message,
                .FixLabel = Property.bEditable ? FString("Clear") : FString(),
                .FixLine = Property.bEditable ? FString::Format("property.reset --entity={} --path={}", FWorldCommands::GetReference(Entity), Path) : FString(),
            });
        }
    }
}
