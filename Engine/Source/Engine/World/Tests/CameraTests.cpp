#include "Components/Data/Components.h"
#include "Components/Library/FCameras.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

TEST_CASE("A camera's detail view allows as many centimeters as its pixels cover")
{
    const TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Camera = World->CreateEntity("Camera");
    Camera.AddComponent<FTransformComponent>().Local.Location = FVector(100.0f, 0.0f, 0.0f);
    FCameraComponent& Lens = Camera.AddComponent<FCameraComponent>();
    Lens.Projection = ECameraProjection::Perspective;
    Lens.FieldOfView = 90.0f;
    World->RefreshTransforms();

    // With 90 degrees, a picture 1000 pixels high shows 2000 centimeters 1000 centimeters away
    const FVector Place(1100.0f, 0.0f, 0.0f);
    CHECK(FCameras::GetDetailView(Camera, 1.0f, 1000.0f).GetAllowedError(Place, 0.0f) == doctest::Approx(2.0f));
    CHECK(FCameras::GetDetailView(Camera, 3.0f, 2000.0f).GetAllowedError(Place, 0.0f) == doctest::Approx(3.0f));

    Camera.EditComponent<FCameraComponent>().Projection = ECameraProjection::Orthographic;
    Camera.EditComponent<FCameraComponent>().ViewSize = 500.0f;
    CHECK(FCameras::GetDetailView(Camera, 1.0f, 1000.0f).GetAllowedError(Place, 0.0f) == doctest::Approx(0.5f));
}
