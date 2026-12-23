#include "Prefabs/MPrefabValues.h"

#include "Components/MComponentRegistry.h"
#include "Prefabs/MPrefabLibrary.h"

MEntity MPrefabValues::Find(const FPrefabLinkComponent& Link)
{
    // Only references differ between a prefab and its unchanged instance, and few prefabs have them
    const MEntity Source = Prefabs.FindPath(Link.Prefab, Link.Path);
    if (!Source.IsValid() || !Prefabs.HasInnerReferences(Link.Prefab))
    {
        return Source;
    }
    if (Link.Prefab != Prefab || Link.Root != Root)
    {
        Prefab = Link.Prefab;
        Root = Link.Root;
        Ids = Prefabs.GetInstanceIds(Prefab, Root);
    }
    if (!Types.HasReferencesTo(Source, Ids))
    {
        return Source;
    }
    if (!Copies)
    {
        Copies = MWorld::Create();
    }

    // The values as they are: the behaviors checked them when the prefab was read
    const MEntity Copy = Copies->CreateEntity(Source.GetName());
    Types.CopyParts(Source, Copy, Ids);
    Copy.SetActive(Source.IsActiveSelf());
    return Copy;
}
