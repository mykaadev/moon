#include "World/Components/CCameraComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Libraries/LCamerasLibrary.h"
#include "World/Objects/MWorld.h"

#include <doctest/doctest.h>

TEST_CASE("A camera's detail view allows as many centimeters as its pixels cover")
{
    const TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Camera = World->CreateEntity("Camera");
    Camera.AddComponent<CTransformComponent>().Local.Location = FVector(100.0f, 0.0f, 0.0f);
    CCameraComponent& Lens = Camera.AddComponent<CCameraComponent>();
    Lens.Projection = ECameraProjection::Perspective;
    Lens.FieldOfView = 90.0f;
    World->RefreshTransforms();

    // With 90 degrees, a picture 1000 pixels high shows 2000 centimeters 1000 centimeters away
    const FVector Place(1100.0f, 0.0f, 0.0f);
    CHECK(LCamerasLibrary::GetDetailView(Camera, 1.0f, 1000.0f).GetAllowedError(Place, 0.0f) == doctest::Approx(2.0f));
    CHECK(LCamerasLibrary::GetDetailView(Camera, 3.0f, 2000.0f).GetAllowedError(Place, 0.0f) == doctest::Approx(3.0f));

    Camera.EditComponent<CCameraComponent>().Projection = ECameraProjection::Orthographic;
    Camera.EditComponent<CCameraComponent>().ViewSize = 500.0f;
    CHECK(LCamerasLibrary::GetDetailView(Camera, 1.0f, 1000.0f).GetAllowedError(Place, 0.0f) == doctest::Approx(0.5f));
}
