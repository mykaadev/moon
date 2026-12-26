#include "Assets/Meshes/Libraries/LMeshDetailLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("Detail is as simple as the pixels of a view allow")
{
    // A pixel covers a centimeter 1000 centimeters away
    const TArray<float> Errors = {0.0f, 1.0f, 4.0f};
    const TArray<FDetailView> Views = {FDetailView::Perspective(FVector::Zero(), 0.001f, 1.0f)};
    const auto PickAt = [&Errors, &Views](float Away)
    {
        // The nearest point of the ball counts, not its middle
        const FVector Center(Away + 50.0f, 0.0f, 0.0f);
        return LMeshDetailLibrary::PickLevel(Errors, LMeshDetailLibrary::GetAllowedError(Views, Center, 50.0f));
    };
    CHECK(PickAt(-20.0f) == 0);
    CHECK(PickAt(990.0f) == 0);
    CHECK(PickAt(1010.0f) == 1);
    CHECK(PickAt(3990.0f) == 1);
    CHECK(PickAt(4010.0f) == 2);
    CHECK(LMeshDetailLibrary::PickLevel({}, 100.0f) == 0);
    CHECK(LMeshDetailLibrary::GetAllowedError({}, FVector(1.0e6f, 0.0f, 0.0f), 1.0f) == 0.0f);

    // Without perspective, distance does not count
    CHECK(FDetailView::Orthographic(0.5f, 2.0f).GetAllowedError(FVector(1.0e6f, 0.0f, 0.0f), 1.0f) == 1.0f);
}

TEST_CASE("A simpler level comes a little late, and a finer one at once")
{
    const TArray<float> Errors = {0.0f, 1.0f, 4.0f};
    CHECK(LMeshDetailLibrary::PickLevel(Errors, 1.05f, 0) == 0);
    CHECK(LMeshDetailLibrary::PickLevel(Errors, 1.05f, 1) == 1);
    CHECK(LMeshDetailLibrary::PickLevel(Errors, 1.2f, 0) == 1);
    CHECK(LMeshDetailLibrary::PickLevel(Errors, 0.95f, 1) == 0);
    CHECK(LMeshDetailLibrary::PickLevel(Errors, 4.1f, 0) == 1);
    CHECK(LMeshDetailLibrary::PickLevel(Errors, 100.0f, 0) == 2);
}

TEST_CASE("A view allows the same error of a surface seen in the surface's own space")
{
    FTransform Space;
    Space.Location = FVector(300.0f, -200.0f, 50.0f);
    Space.Scale = FVector(4.0f, 4.0f, 4.0f);
    FDetailView View = FDetailView::Perspective(FVector(5000.0f, 100.0f, 900.0f), 0.002f, 1.5f);
    View.Base = 3.0f;
    const FVector Local(20.0f, 30.0f, 40.0f);
    const float World = View.GetAllowedError(Space.TransformPosition(Local), 40.0f);
    CHECK(View.ToLocal(Space).GetAllowedError(Local, 10.0f) * 4.0f == doctest::Approx(World).epsilon(0.001));

    // With uneven scale it allows less rather than more
    Space.Scale = FVector(4.0f, 1.0f, 4.0f);
    CHECK(View.ToLocal(Space).GetAllowedError(Local, 0.0f) * 4.0f
        <= View.GetAllowedError(Space.TransformPosition(Local), 0.0f));
}
