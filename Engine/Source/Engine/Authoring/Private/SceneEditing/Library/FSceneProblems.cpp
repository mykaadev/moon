#include "SceneEditing/Library/FSceneProblems.h"

#include "Assets/FAssetId.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Reflection/FAnyValue.h"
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
            FSceneProblem Unplaced;
            Unplaced.Entity = Entity;
            Unplaced.Path = "Sprite";
            Unplaced.Message = "has a sprite but no transform, so it is never drawn.";
            Unplaced.FixLabel = "Add Transform";
            Unplaced.FixLine = FString::Format(
                "component.add --entity={} --component=Transform", FWorldCommands::GetReference(Entity));
            Problems.Add(MoveTemp(Unplaced));
        }
    });
    return Problems;
}

bool FSceneProblems::CanHaveProblem(const FPropertyInfo& Property)
{
    // A list by its elements
    const EPropertyType Type = Property.List != nullptr ? Property.List->Element.Type : Property.Type;
    return Type == EPropertyType::AssetId || Type == EPropertyType::EntityRef || Type == EPropertyType::Struct
        || Type == EPropertyType::AnyOf;
}

void FSceneProblems::FindInProperties(MEntity Entity, const FStructInfo& Struct, const void* Object, FStringView Prefix,
    const MAssetRegistry& Assets, TArray<FSceneProblem>& Problems)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (!CanHaveProblem(Property))
        {
            continue;
        }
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

    // A reference that points at nothing, or text that no type can read; the fix sets it back to its default
    FString Message;
    if (Property.Type == EPropertyType::AnyOf)
    {
        const FAnyValue& Any = *static_cast<const FAnyValue*>(Value);
        Message = Any.GetProblem().IsEmpty() ? FString() : Any.GetProblem() + ".";
        if (Any.IsSet())
        {
            FindInProperties(Entity, *Any.GetStruct(), Any.GetAddress(), Path, Assets, Problems);
        }
    }
    if (Property.Type == EPropertyType::AssetId)
    {
        const FAssetId& Asset = *static_cast<const FAssetId*>(Value);
        if (Asset.IsValid() && Assets.FindAsset(Asset) == nullptr)
        {
            Message = FString::Format("points at the asset {}, which no longer exists.", Asset);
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
    if (Message.IsEmpty())
    {
        return;
    }
    FSceneProblem Dangling;
    Dangling.Entity = Entity;
    Dangling.Path = FString(Path);
    Dangling.Message = MoveTemp(Message);
    if (Property.bEditable)
    {
        Dangling.FixLabel = "Clear";
        Dangling.FixLine =
            FString::Format("property.reset --entity={} --path={}", FWorldCommands::GetReference(Entity), Path);
    }
    Problems.Add(MoveTemp(Dangling));
}
