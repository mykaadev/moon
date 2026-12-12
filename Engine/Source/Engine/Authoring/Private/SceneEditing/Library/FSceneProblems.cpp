#include "SceneEditing/Library/FSceneProblems.h"

#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Reflection/Library/FReflection.h"
#include "World/FEntityRef.h"

TArray<FSceneProblem> FSceneProblems::Find(MWorld& World, const MComponentRegistry& Types, const MAssetRegistry& Assets)
{
    TArray<FSceneProblem> Problems;
    World.Each<FNameComponent>(
        [&](MEntity Entity, const FNameComponent&)
    {
        // Made by a system and never saved, so nothing the author could fix
        if (Entity.HasComponent<FGeneratedComponent>())
        {
            return;
        }
        for (const FComponentPart& Part : Types.GetParts(Entity))
        {
            const FString& Prefix = Part.Index > 0 ? Part.Key : Part.Type->Struct->DisplayName;
            FindInProperties(Entity, *Part.Type->Struct, Part.Object, Prefix, Assets, Problems);
        }
        if (Entity.HasComponent<FSpriteComponent>() && !Entity.HasComponent<FTransformComponent>())
        {
            Problems.Add({
                .Entity = Entity,
                .Path = "Sprite",
                .Message = "has a sprite but no transform, so it is never drawn.",
                .FixLabel = "Add Transform",
                .FixLine = FString::Format(
                    "component.add --entity={} --component=Transform", FWorldCommands::GetReference(Entity)),
            });
        }
    });
    return Problems;
}

void FSceneProblems::FindInProperties(MEntity Entity, const FStructInfo& Struct, const void* Object, FStringView Prefix,
    const MAssetRegistry& Assets, TArray<FSceneProblem>& Problems)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        const void* const Value = Property.GetAddress(const_cast<void*>(Object));
        FindInValue(Entity, Property, Value, FString::Format("{}.{}", Prefix, Property.Name), Assets, Problems);
    }
}

void FSceneProblems::FindInValue(MEntity Entity, const FPropertyInfo& Property, const void* Value, FStringView Path,
    const MAssetRegistry& Assets, TArray<FSceneProblem>& Problems)
{
    if (Property.Type == EPropertyType::Struct)
    {
        FindInProperties(Entity, *Property.Struct, Value, Path, Assets, Problems);
        return;
    }
    if (Property.Type == EPropertyType::List)
    {
        for (int32 Index = 0; Index < Property.List->GetNum(Value); ++Index)
        {
            const void* const Element = Property.List->GetElement(const_cast<void*>(Value), Index);
            FindInValue(
                Entity, Property.List->Element, Element, FString::Format("{}[{}]", Path, Index), Assets, Problems);
        }
        return;
    }

    // A reference that points at nothing: the fix sets it back to its default, which points at nothing on purpose
    FString Message;
    if (Property.Type == EPropertyType::AssetId && Property.ToText != nullptr)
    {
        const FString Id = Property.ToText(Value);
        const TOptional<FAssetId> Asset = FAssetId::Parse(Id);
        if (Asset.IsSet() && Asset->IsValid() && Assets.FindAsset(Asset.GetValue()) == nullptr)
        {
            Message = FString::Format("points at the asset {}, which no longer exists.", Id);
        }
    }
    else if (Property.Type == EPropertyType::EntityRef)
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
            .Path = FString(Path),
            .Message = Message,
            .FixLabel = Property.bEditable ? FString("Clear") : FString(),
            .FixLine = Property.bEditable
                ? FString::Format("property.reset --entity={} --path={}", FWorldCommands::GetReference(Entity), Path)
                : FString(),
        });
    }
}
