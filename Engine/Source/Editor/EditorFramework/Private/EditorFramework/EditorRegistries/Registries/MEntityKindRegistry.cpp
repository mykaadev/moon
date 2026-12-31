#include "EditorFramework/EditorRegistries/Registries/MEntityKindRegistry.h"

const FEntityKindDesc* MEntityKindRegistry::FindKind(FEntity Entity) const
{
    // The editor asks this for all entities in each frame, so the order is looked at before the entity
    const FEntityKindDesc* Best = nullptr;
    for (const FEntityKindDesc& Each : GetAll())
    {
        if ((Best == nullptr || Each.Order < Best->Order) && Each.IsOn(Entity))
        {
            Best = &Each;
        }
    }
    return Best;
}

TArray<const FEntityKindDesc*> MEntityKindRegistry::GetSorted() const
{
    TArray<const FEntityKindDesc*> Sorted;
    for (const FEntityKindDesc& Each : GetAll())
    {
        Sorted.Add(&Each);
    }
    Sorted.StableSort([](const FEntityKindDesc* Left, const FEntityKindDesc* Right)
    {
        return Left->Order < Right->Order;
    });
    return Sorted;
}
