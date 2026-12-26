#include "World/Libraries/LGeneratedChildrenLibrary.h"

#include "World/Components/CGeneratedComponent.h"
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
    for (const FEntity Child : Gather(Maker))
    {
        Child.Destroy();
    }
}
