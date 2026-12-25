#include "ComponentRegistryTestTypes.h"
#include "Components/Data/Components.h"
#include "Components/Library/FEntityProperties.h"
#include "Components/MComponentRegistry.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

TEST_CASE("A path reads a number, a switch, a text and a value of an enum of an entity")
{
    MComponentRegistry Types;
    Types.Register<FRegistryTestLinksComponent>();
    const TUniquePtr<MWorld> World = MWorld::Create(&Types);
    const MEntity Door = World->CreateEntity("Door");
    FTransformComponent& Transform = Door.FindOrAddComponent<FTransformComponent>();
    Transform.Local.Location = FVector(1.0f, 2.0f, 12.5f);
    Door.AddComponent<FSpriteComponent>().Piece = FString("Open");
    Door.AddComponent<FCameraComponent>();

    CHECK(*FEntityProperties::ReadText(Door, "Transform.Local.Location.Z") == "12.5");
    CHECK(*FEntityProperties::ReadText(Door, " Sprite.bVisible ") == "true");
    CHECK(*FEntityProperties::ReadText(Door, "Sprite.Piece") == "Open");
    CHECK(*FEntityProperties::ReadText(Door, "Sprite.DrawOrder") == "0");
    CHECK(*FEntityProperties::ReadText(Door, "Camera.Projection") == "Orthographic");

    // What cannot be read says why
    CHECK(FEntityProperties::ReadText(Door, "Transform").GetError().Message.Contains("must name a component and a property"));
    CHECK(FEntityProperties::ReadText(Door, "Wings.Size").GetError().Message.Contains("No registered component is named 'Wings'"));
    CHECK(FEntityProperties::ReadText(Door, "Transform.Local.Location.W").GetError().Message.Contains("Location has no 'W'"));
    CHECK(FEntityProperties::ReadText(Door, "Transform.Local.Location.Z.X").IsError());
    CHECK(FEntityProperties::ReadText(Door, "PointLight.Intensity").GetError().Message.Contains("'Door' has no"));
    CHECK(FEntityProperties::ReadText(MEntity(), "Sprite.Piece").IsError());

    // A path found once reads the entity as it is now
    const TResult<FEntityProperty> Height = FEntityProperties::Parse(Types, "Transform.Local.Location.Z");
    REQUIRE(Height.IsOk());
    CHECK(Height->GetType() == EPropertyType::Float);
    Door.EditComponent<FTransformComponent>().Local.Location.Z = 7.0f;
    CHECK(FEntityProperties::ReadNumber(*Height, FEntityProperties::FindValue(*Height, Door)) == 7.0f);
}

TEST_CASE("The paths to pick from are those that can be read, and lead to a property")
{
    MComponentRegistry Types;
    Types.Register<FRegistryTestLinksComponent>();
    Types.RegisterSceneSettings<FRegistryTestGameSettings>();
    const TArray<FString> Paths = FEntityProperties::GetPaths(Types);
    CHECK(Paths.Contains("Transform.Local.Location.Z"));
    CHECK(Paths.Contains("Sprite.bVisible"));
    CHECK(Paths.Contains("Sprite.Size.Y"));
    CHECK_FALSE(Paths.Contains("Sprite.Size"));
    CHECK(FEntityProperties::GetPaths(Types, true).Contains("Sprite.Size"));
    CHECK_FALSE(Paths.Contains("Sprite.Texture"));
    CHECK_FALSE(Paths.Contains("RegistryTestLinks.Links"));
    CHECK_FALSE(Paths.Contains("RegistryTestGameSettings.Speed"));
    for (const FString& Path : Paths)
    {
        CHECK(FEntityProperties::Parse(Types, Path).IsOk());
    }
}

TEST_CASE("Two values compare as numbers when both are, and as texts otherwise")
{
    CHECK(FEntityProperties::Compare("10", EComparison::More, "9"));
    CHECK(FEntityProperties::Compare("0.1", EComparison::Equal, " 0.10 "));
    CHECK(FEntityProperties::Compare("3", EComparison::AtLeast, "3"));
    CHECK(FEntityProperties::Compare("3", EComparison::AtMost, "3"));
    CHECK_FALSE(FEntityProperties::Compare("3", EComparison::Less, "3"));
    CHECK(FEntityProperties::Compare("-1", EComparison::Less, "0"));
    CHECK(FEntityProperties::Compare("true", EComparison::Equal, "True"));
    CHECK(FEntityProperties::Compare("Open", EComparison::NotEqual, "Closed"));
    CHECK_FALSE(FEntityProperties::Compare("Open", EComparison::More, "Closed"));
}
