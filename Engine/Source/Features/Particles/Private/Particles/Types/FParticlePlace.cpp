#include "Particles/Types/FParticlePlace.h"

FParticlePlace FParticlePlace::Make(const FTransform& Transform)
{
    FParticlePlace Place;
    Place.Location = Transform.Location;
    Place.Forward = Transform.Rotation.RotateVector(FVector::Forward()) * Transform.Scale.X;
    Place.Right = Transform.Rotation.RotateVector(FVector::Right()) * Transform.Scale.Y;
    Place.Up = Transform.Rotation.RotateVector(FVector::Up()) * Transform.Scale.Z;
    Place.Scale = (Transform.Scale.X + Transform.Scale.Y + Transform.Scale.Z) / 3.0f;
    return Place;
}

FParticlePlace FParticlePlace::MakeFlat(const FTransform& Transform, const FScenePlane& Plane)
{
    FParticlePlace Place = Make(Transform);
    if (Plane.Plane == EScenePlane::TopDown)
    {
        // Seen from above, an entity faces along its forward, which is up on the picture
        const FVector Depth = Place.Up;
        Place.Up = Place.Forward;
        Place.Forward = Depth;
    }
    Place.bFlat = true;
    return Place;
}

FVector FParticlePlace::DirectionToLocal(const FVector& World) const
{
    const auto Along = [&World](const FVector& Axis) { return FVector::DotProduct(World, Axis) / LMathLibrary::Max(FVector::DotProduct(Axis, Axis), 1.0e-12f); };
    return FVector(Along(Forward), Along(Right), Along(Up));
}
