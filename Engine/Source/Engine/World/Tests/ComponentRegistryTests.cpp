#include "ComponentRegistryTestTypes.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Types/FEntityRef.h"

#include <doctest/doctest.h>

TEST_CASE("Registering scene settings again does not turn another component into scene settings")
{
    MComponentRegistry Types;
    Types.RegisterSceneSettings<FRegistryTestGameSettings>();
    Types.Register<CRegistryTestLinksComponent>();
    Types.RegisterSceneSettings<FRegistryTestGameSettings>();

    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Settings = World->CreateEntity("Settings");
    CHECK(Types.AddSceneSettings(Settings));
    CHECK(Settings.HasComponent<FRegistryTestGameSettings>());
    CHECK_FALSE(Settings.HasComponent<CRegistryTestLinksComponent>());
}

TEST_CASE("A registered struct of settings is found by its key, is no component, and is made with its defaults")
{
    MComponentRegistry Types;
    Types.RegisterStruct<FRegistryTestGameSettings>();
    Types.RegisterStruct<FRegistryTestGameSettings>();
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<FRegistryTestGameSettings>();
    CHECK(Types.GetStructs().Num() == 1);
    CHECK(Types.FindStruct("RegistryTestGameSettings") == &Struct);
    CHECK(Types.FindStruct("RegistryTestStop") == nullptr);
    CHECK(Types.FindByAnyName("RegistryTestGameSettings") == nullptr);

    float Speed = 0.0f;
    Struct.WithNew([&Speed](void* Object)
    {
        Speed = static_cast<FRegistryTestGameSettings*>(Object)->Speed;
    });
    CHECK(Speed == 100.0f);
}

TEST_CASE("A settings file is one table named by its struct's key, read back with its lists")
{
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<FRegistryTestGameSettings>();
    FRegistryTestGameSettings Written;
    Written.Speed = 250.0f;
    Written.Stops.SetNum(2);
    Written.Stops[1].Wait = 4.0f;
    const FString Document = LPropertyTextLibrary::WriteDocument(Struct, &Written, "RegistryTestGameSettings");
    CHECK(Document == "[RegistryTestGameSettings]\nSpeed = 250.0\n\n[[RegistryTestGameSettings.Stops]]\n\n[[RegistryTestGameSettings.Stops]]\nWait = 4.0\n");

    FRegistryTestGameSettings Read;
    REQUIRE(LPropertyTextLibrary::ReadDocument(Struct, &Read, Document, "RegistryTestGameSettings").IsOk());
    CHECK(Read.Speed == 250.0f);
    REQUIRE(Read.Stops.Num() == 2);
    CHECK(Read.Stops[0].Wait == 1.0f);
    CHECK(Read.Stops[1].Wait == 4.0f);
}

TEST_CASE("Reading a settings file of another struct fails and names both tables; unknown keys are listed")
{
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<FRegistryTestGameSettings>();
    FRegistryTestGameSettings Read;
    const TResult<void> Other = LPropertyTextLibrary::ReadDocument(Struct, &Read, "[ShipGameSettings]\nSpeed = 2.0\n", "RegistryTestGameSettings");
    REQUIRE(Other.IsError());
    CHECK(Other.GetError().Message.Contains("[ShipGameSettings]"));
    CHECK(Other.GetError().Message.Contains("[RegistryTestGameSettings]"));

    TArray<FString> Unknown;
    REQUIRE(LPropertyTextLibrary::ReadDocument(Struct, &Read, "[RegistryTestGameSettings]\nSped = 2.0\n\n[[RegistryTestGameSettings.Stops]]\nWiat = 3.0\n", "RegistryTestGameSettings", &Unknown).IsOk());
    Unknown.Sort();
    CHECK(Unknown == TArray<FString>{"Sped", "Stops[0].Wiat"});
}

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

TEST_CASE("Entity references inside values of any type follow the ids they map to")
{
    MComponentRegistry Types;
    Types.Register<CRegistryTestActsComponent>();
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntityId Old = FEntityId::New();
    const FEntityId New = FEntityId::New();
    const FEntity Holder = World->CreateEntity("Holder");
    CRegistryTestActsComponent& Acts = Holder.AddComponent<CRegistryTestActsComponent>();
    Acts.Then.SetNum(2);
    TMap<FEntityId, FEntityId> Ids;
    Ids.Add(Old, New);
    CHECK_FALSE(Types.HasReferencesTo(Holder, Ids));

    Holder.EditComponent<CRegistryTestActsComponent>().First.Set<FRegistryTestGoTo>().Target.Id = Old;
    Holder.EditComponent<CRegistryTestActsComponent>().Then[1].Set<FRegistryTestGoTo>().Target.Id = Old;
    CHECK(Types.HasReferencesTo(Holder, Ids));
    Types.RemapReferences(Holder, Ids);
    const CRegistryTestActsComponent& Changed = Holder.GetComponent<CRegistryTestActsComponent>();
    CHECK(Changed.First.Find<FRegistryTestGoTo>()->Target.Id == New);
    CHECK_FALSE(Changed.Then[0].IsSet());
    CHECK(Changed.Then[1].Find<FRegistryTestGoTo>()->Target.Id == New);
}

TEST_CASE("A data file with a value of an unknown type is read, and written again as it was")
{
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<CRegistryTestActsComponent>();
    const FString Text = FString::Format("[{}]\nFirst = {{ Type = \"Jump\", Height = 2.5 }}\n", MComponentRegistry::GetKey(Struct));
    CRegistryTestActsComponent Acts;
    REQUIRE(LDataFilesLibrary::Read(Struct, &Acts, Text, "Acts").IsOk());
    CHECK_FALSE(Acts.First.IsSet());
    CHECK(LDataFilesLibrary::Write(Struct, &Acts, Text) == Text);
}
