#include "Components/Library/FGeneratedChildren.h"

#include "Components/Data/Components.h"
#include "World/MWorld.h"

TArray<MEntity> FGeneratedChildren::Gather(MEntity Maker)
{
    TArray<MEntity> Children = Maker.GetChildren();
    Children.RemoveAll([](const MEntity& Child)
    {
        return !Child.HasComponent<FGeneratedComponent>();
    });
    return Children;
}

MEntity FGeneratedChildren::FindOrMake(MEntity Maker, uint64 Key, FStringView Name)
{
    for (const MEntity Child : Maker.GetChildren())
    {
        const FGeneratedComponent* const Generated = Child.FindComponent<FGeneratedComponent>();
        if (Generated != nullptr && Generated->Key == Key)
        {
            return Child;
        }
    }
    return Make(Maker, Key, Name);
}

MEntity FGeneratedChildren::Make(MEntity Maker, uint64 Key, FStringView Name)
{
    const MEntity Child = Maker.GetWorld()->CreateEntity(Name);
    Child.AddComponent<FGeneratedComponent>({.Key = Key});
    Child.AddComponent<FTransformComponent>();
    Child.SetParent(Maker);
    return Child;
}

void FGeneratedChildren::DestroyAll(MEntity Maker)
{
    for (const MEntity Child : Gather(Maker))
    {
        Child.Destroy();
    }
}
