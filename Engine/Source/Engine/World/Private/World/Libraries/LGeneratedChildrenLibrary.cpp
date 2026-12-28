#include "World/Libraries/LGeneratedChildrenLibrary.h"

#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

TArray<FEntity> LGeneratedChildrenLibrary::Gather(FEntity Maker)
{
    TArray<FEntity> Children = Maker.GetChildren();
    Children.RemoveAll([](const FEntity& Child)
    {
        return !Child.HasComponent<CGeneratedComponent>();
    });
    return Children;
}

FEntity LGeneratedChildrenLibrary::FindOrMake(FEntity Maker, uint64 Key, FStringView Name)
{
    for (const FEntity Child : Maker.GetChildren())
    {
        const CGeneratedComponent* const Generated = Child.FindComponent<CGeneratedComponent>();
        if (Generated != nullptr && Generated->Key == Key)
        {
            return Child;
        }
    }
    return Make(Maker, Key, Name);
}

FEntity LGeneratedChildrenLibrary::Make(FEntity Maker, uint64 Key, FStringView Name)
{
    const FEntity Child = Maker.GetWorld()->CreateEntity(Name);
    Child.AddComponent<CGeneratedComponent>().Key = Key;
    Child.AddComponent<CTransformComponent>();
    Child.SetParent(Maker);
    return Child;
}

void LGeneratedChildrenLibrary::DestroyAll(FEntity Maker)
{
    DestroyFrom(Maker, 0);
}

void LGeneratedChildrenLibrary::DestroyFrom(FEntity Maker, int32 Num, uint64 Kept)
{
    for (const FEntity Child : Gather(Maker))
    {
        const uint64 Key = Child.GetComponent<CGeneratedComponent>().Key;
        if (Key >= static_cast<uint64>(Num) && Key != Kept)
        {
            Child.Destroy();
        }
    }
}

void LGeneratedChildrenLibrary::SetLocation(FEntity Child, const FVector& Location)
{
    if (Child.GetComponent<CTransformComponent>().Local.Location != Location)
    {
        Child.EditComponent<CTransformComponent>().Local.Location = Location;
    }
}

void LGeneratedChildrenLibrary::SetMesh(FEntity Child, FAssetId Mesh)
{
    if (Child.HasComponent<CStaticMeshComponent>())
    {
        Child.SetIfChanged(&CStaticMeshComponent::Mesh, Mesh);
    }
    else
    {
        Child.AddComponent<CStaticMeshComponent>().Mesh = Mesh;
    }
}
