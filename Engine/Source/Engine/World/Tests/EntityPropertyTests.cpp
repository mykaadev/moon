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

    // To compare needs no text
    CHECK(*LEntityPropertiesLibrary::Compare(Door, "Transform.Local.Location.Z", EComparison::More, " 12 "));
    CHECK(*LEntityPropertiesLibrary::Compare(Door, "Sprite.DrawOrder", EComparison::Equal, "0"));
    CHECK(*LEntityPropertiesLibrary::Compare(Door, "Sprite.bVisible", EComparison::Equal, "True"));
    CHECK(*LEntityPropertiesLibrary::Compare(Door, "Camera.Projection", EComparison::NotEqual, "Perspective"));
    CHECK(LEntityPropertiesLibrary::Compare(Door, "PointLight.Intensity", EComparison::More, "0").IsError());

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
