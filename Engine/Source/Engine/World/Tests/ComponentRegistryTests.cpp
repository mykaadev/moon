#include "ComponentRegistryTestTypes.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

#include <doctest/doctest.h>

TEST_CASE("Entity references inside a list of structs follow the ids they map to")
{
    MComponentRegistry Types;
    Types.Register<CRegistryTestLinksComponent>();
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntityId Old = FEntityId::New();
    const FEntityId New = FEntityId::New();
    const FEntityId Other = FEntityId::New();
    const FEntity Holder = World->CreateEntity("Holder");
    CRegistryTestLinksComponent& Links = Holder.AddComponent<CRegistryTestLinksComponent>();
    Links.Links.SetNum(3);
    Links.Links[0].Target.Id = Old;
    Links.Links[2].Target.Id = Other;

    TMap<FEntityId, FEntityId> Ids;
    Ids.Add(Old, New);
    CHECK(Types.HasReferencesTo(Holder, Ids));
    Types.RemapReferences(Holder, Ids);
    CHECK(Holder.GetComponent<CRegistryTestLinksComponent>().Links[0].Target.Id == New);
    CHECK_FALSE(Holder.GetComponent<CRegistryTestLinksComponent>().Links[1].Target.IsSet());
    CHECK(Holder.GetComponent<CRegistryTestLinksComponent>().Links[2].Target.Id == Other);
}
