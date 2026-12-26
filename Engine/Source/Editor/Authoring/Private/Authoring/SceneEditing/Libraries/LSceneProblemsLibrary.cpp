#include "Authoring/SceneEditing/Libraries/LSceneProblemsLibrary.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetId.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Reflection/Types/FAnyValue.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Types/FEntityRef.h"

TArray<FSceneProblem> LSceneProblemsLibrary::Find(MWorld& World, const MComponentRegistry& Types, const MAssetRegistry& Assets)
{
    TArray<FSceneProblem> Problems;
    World.Each<CNameComponent>(
        [&](FEntity Entity, const CNameComponent&)
    {
        // Made by a system and never saved, so nothing the author could fix
        if (Entity.HasComponent<CGeneratedComponent>())
        {
            return;
        }
        for (const FComponentPart& Part : Types.GetParts(Entity))
        {
            const int32 First = Problems.Num();
            FindInProperties(Entity, *Part.Type->Struct, Part.Object, Assets, Problems);
            AddToPaths(Problems, First, Part.Index > 0 ? Part.Key : Part.Type->Struct->DisplayName);
        }
        if (Entity.HasComponent<CSpriteComponent>() && !Entity.HasComponent<CTransformComponent>())
        {
            FSceneProblem Unplaced;
            Unplaced.Entity = Entity;
            Unplaced.Path = "Sprite";
            Unplaced.Message = "has a sprite but no transform, so it is never drawn.";
            Unplaced.FixLabel = FString(AddTransformLabel);
            Problems.Add(MoveTemp(Unplaced));
        }
    });
    AddFixLines(Problems);
    return Problems;
}

void LSceneProblemsLibrary::AddFixLines(TArray<FSceneProblem>& Problems)
{
    TArray<FEntity> Entities;
    Entities.Reserve(Problems.Num());
    for (const FSceneProblem& Problem : Problems)
    {
        Entities.Add(Problem.Entity);
    }
    const TArray<FString> References = LWorldCommandsLibrary::GetReferences(Entities);
    for (int32 Index = 0; Index < Problems.Num(); ++Index)
    {
        FSceneProblem& Problem = Problems[Index];
        if (Problem.FixLabel == ClearLabel)
        {
            Problem.FixLine = FString::Format("property.reset --entity={} --path={}", References[Index], Problem.Path);
        }
        else if (Problem.FixLabel == AddTransformLabel)
        {
            Problem.FixLine = FString::Format("component.add --entity={} --component=Transform", References[Index]);
        }
    }
}

bool LSceneProblemsLibrary::CanHaveProblem(const FPropertyInfo& Property)
{
    // A list by its elements
    const EPropertyType Type = Property.List != nullptr ? Property.List->Element.Type : Property.Type;
    return Type == EPropertyType::AssetId || Type == EPropertyType::EntityRef || Type == EPropertyType::Struct
        || Type == EPropertyType::AnyOf;
}

void LSceneProblemsLibrary::AddToPaths(TArray<FSceneProblem>& Problems, int32 First, FStringView Part)
{
    for (int32 Index = First; Index < Problems.Num(); ++Index)
    {
        Problems[Index].Path = Part + Problems[Index].Path;
    }
}

void LSceneProblemsLibrary::FindInProperties(FEntity Entity, const FStructInfo& Struct, const void* Object,
    const MAssetRegistry& Assets, TArray<FSceneProblem>& Problems)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (!CanHaveProblem(Property))
        {
            continue;
        }
        const void* const Value = Property.GetAddress(const_cast<void*>(Object));
        const int32 First = Problems.Num();
        FindInValue(Entity, Property, Value, Assets, Problems);
        if (Problems.Num() > First)
        {
            AddToPaths(Problems, First, FString::Format(".{}", Property.Name));
        }
    }
}

void LSceneProblemsLibrary::FindInValue(FEntity Entity, const FPropertyInfo& Property, const void* Value,
    const MAssetRegistry& Assets, TArray<FSceneProblem>& Problems)
{
    if (Property.Type == EPropertyType::Struct)
    {
        FindInProperties(Entity, *Property.Struct, Value, Assets, Problems);
        return;
    }
    if (Property.Type == EPropertyType::List)
    {
        for (int32 Index = 0; Index < Property.List->GetNum(Value); ++Index)
        {
            const void* const Element = Property.List->GetElement(const_cast<void*>(Value), Index);
            const int32 First = Problems.Num();
            FindInValue(Entity, Property.List->Element, Element, Assets, Problems);
            if (Problems.Num() > First)
            {
                AddToPaths(Problems, First, FString::Format("[{}]", Index));
            }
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
            FindInProperties(Entity, *Any.GetStruct(), Any.GetAddress(), Assets, Problems);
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
    Dangling.Message = MoveTemp(Message);
    if (Property.bEditable)
    {
        Dangling.FixLabel = FString(ClearLabel);
    }
    Problems.Add(MoveTemp(Dangling));
}
