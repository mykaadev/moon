#include "ComponentRegistryTestTypes.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

#include <doctest/doctest.h>

TEST_CASE("A path reads a number, a switch, a text and a value of an enum of an entity")
{
    MComponentRegistry Types;
    Types.Register<CRegistryTestLinksComponent>();
    const TUniquePtr<MWorld> World = MWorld::Create(&Types);
    const FEntity Door = World->CreateEntity("Door");
    CTransformComponent& Transform = Door.FindOrAddComponent<CTransformComponent>();
    Transform.Local.Location = FVector(1.0f, 2.0f, 12.5f);
    Door.AddComponent<CSpriteComponent>().Piece = FString("Open");
    Door.AddComponent<CCameraComponent>();

    CHECK(*LEntityPropertiesLibrary::ReadText(Door, "Transform.Local.Location.Z") == "12.5");
    CHECK(*LEntityPropertiesLibrary::ReadText(Door, " Sprite.bVisible ") == "true");
    CHECK(*LEntityPropertiesLibrary::ReadText(Door, "Sprite.Piece") == "Open");
    CHECK(*LEntityPropertiesLibrary::ReadText(Door, "Sprite.DrawOrder") == "0");
    CHECK(*LEntityPropertiesLibrary::ReadText(Door, "Camera.Projection") == "Orthographic");

    // What cannot be read says why
    CHECK(LEntityPropertiesLibrary::ReadText(Door, "Transform").GetError().Message.Contains("must name a component and a property"));
    CHECK(LEntityPropertiesLibrary::ReadText(Door, "Wings.Size").GetError().Message.Contains("No registered component is named 'Wings'"));
    CHECK(LEntityPropertiesLibrary::ReadText(Door, "Transform.Local.Location.W").GetError().Message.Contains("Location has no 'W'"));
    CHECK(LEntityPropertiesLibrary::ReadText(Door, "Transform.Local.Location.Z.X").IsError());
    CHECK(LEntityPropertiesLibrary::ReadText(Door, "PointLight.Intensity").GetError().Message.Contains("'Door' has no"));
    CHECK(LEntityPropertiesLibrary::ReadText(FEntity(), "Sprite.Piece").IsError());

    // A path found once reads the entity as it is now
    const TResult<FEntityProperty> Height = LEntityPropertiesLibrary::Parse(Types, "Transform.Local.Location.Z");
    REQUIRE(Height.IsOk());
    CHECK(Height->GetType() == EPropertyType::Float);
    Door.EditComponent<CTransformComponent>().Local.Location.Z = 7.0f;
    CHECK(LEntityPropertiesLibrary::ReadNumber(*Height, LEntityPropertiesLibrary::FindValue(*Height, Door)) == 7.0f);
}

TEST_CASE("The paths to pick from are those that can be read, and lead to a property")
{
    MComponentRegistry Types;
    Types.Register<CRegistryTestLinksComponent>();
    Types.RegisterSceneSettings<FRegistryTestGameSettings>();
    const TArray<FString> Paths = LEntityPropertiesLibrary::GetPaths(Types);
    CHECK(Paths.Contains("Transform.Local.Location.Z"));
    CHECK(Paths.Contains("Sprite.bVisible"));
    CHECK(Paths.Contains("Sprite.Size.Y"));
    CHECK_FALSE(Paths.Contains("Sprite.Size"));
    CHECK(LEntityPropertiesLibrary::GetPaths(Types, true).Contains("Sprite.Size"));
    CHECK_FALSE(Paths.Contains("Sprite.Texture"));
    CHECK_FALSE(Paths.Contains("RegistryTestLinks.Links"));
    CHECK_FALSE(Paths.Contains("RegistryTestGameSettings.Speed"));
    for (const FString& Path : Paths)
    {
        CHECK(LEntityPropertiesLibrary::Parse(Types, Path).IsOk());
    }
}

TEST_CASE("Two values compare as numbers when both are, and as texts otherwise")
{
    CHECK(LEntityPropertiesLibrary::Compare("10", EComparison::More, "9"));
    CHECK(LEntityPropertiesLibrary::Compare("0.1", EComparison::Equal, " 0.10 "));
    CHECK(LEntityPropertiesLibrary::Compare("3", EComparison::AtLeast, "3"));
    CHECK(LEntityPropertiesLibrary::Compare("3", EComparison::AtMost, "3"));
    CHECK_FALSE(LEntityPropertiesLibrary::Compare("3", EComparison::Less, "3"));
    CHECK(LEntityPropertiesLibrary::Compare("-1", EComparison::Less, "0"));
    CHECK(LEntityPropertiesLibrary::Compare("true", EComparison::Equal, "True"));
    CHECK(LEntityPropertiesLibrary::Compare("Open", EComparison::NotEqual, "Closed"));
    CHECK_FALSE(LEntityPropertiesLibrary::Compare("Open", EComparison::More, "Closed"));
}
