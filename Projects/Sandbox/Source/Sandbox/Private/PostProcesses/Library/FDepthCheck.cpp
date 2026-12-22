#include "PostProcesses/Library/FDepthCheck.h"

#include "Components/Data/Components.h"
#include "Math/FDoubleVector.h"
#include "PostProcesses/DepthCheckTypes.h"
#include "Rendering/Library/FShaderLayout.h"
#include "Rendering/MPostProcesses.h"
#include "World/MWorld.h"

#include "Shaders/DepthCheck.layout.h"
#include "Shaders/DepthCheck.spv.h"

// A surface as the shader reads it
struct FDepthCheckPlane final
{
    /** The direction it faces, and how far it is from the eye along that */
    FVector Normal;
    float Distance = 0.0f;
};

// What the shader reads: the camera as its components say, not as the renderer has it, and the surfaces
struct FDepthCheckParameters final
{
    /** Where the eye is, and half the height that it sees a centimeter in front of it */
    FVector Eye;
    float HalfHeight = 0.0f;

    /** Which way it looks, and 1 without perspective */
    FVector Forward;
    uint32 Flat = 0;

    /** Which way is up for it, and how far from the surfaces a place may be */
    FVector Up;
    float Allowed = 0.0f;

    /** The surfaces */
    FDepthCheckPlane Planes[3];
};
static_assert(FShaderLayout::Matches<FDepthCheckPlane>(DepthCheckLayout, "FDepthCheckPlane"));
static_assert(FShaderLayout::Matches<FDepthCheckParameters>(DepthCheckLayout, "FDepthCheckParameters"));
static_assert(sizeof(FDepthCheckParameters) == FPostProcessParameters::MaxBytes, "The check uses every byte a pass has.");

void FDepthCheck::Register(MPostProcesses& PostProcesses)
{
    const auto Gather = [](MWorld&, MEntity Camera, FPostProcessParameters& Out)
    {
        const TOptional<FDepthCheckParameters> Parameters = GetParameters(Camera);
        if (Parameters.IsSet())
        {
            Out.Set(Parameters.GetValue());
        }
        return Parameters.IsSet();
    };
    FPostProcessDesc Check;
    Check.Name = "sandbox.depth_check";
    Check.Label = "Depth check";
    Check.Shader = "DepthCheck";
    Check.Spirv = DepthCheckSpirv;
    Check.bReadsDepth = true;
    Check.Gather = Gather;
    PostProcesses.Register(MoveTemp(Check));

    // After the first, so an address left over from it would show
    FPostProcessDesc Blind;
    Blind.Name = "sandbox.depth_check_blind";
    Blind.Label = "Depth check without depth";
    Blind.Shader = "DepthCheck";
    Blind.Spirv = DepthCheckSpirv;
    Blind.Fragment = "BlindMain";
    Blind.Order = 1;
    Blind.Gather = Gather;
    PostProcesses.Register(MoveTemp(Blind));
}

TOptional<FDepthCheckParameters> FDepthCheck::GetParameters(MEntity Camera)
{
    const FDepthCheckComponent* const Check = Camera.FindComponent<FDepthCheckComponent>();
    if (Check == nullptr)
    {
        return {};
    }
    const FTransform& Place = Camera.GetComponent<FTransformComponent>().World;
    const FCameraComponent& Lens = Camera.GetComponent<FCameraComponent>();
    const bool bFlat = Lens.Projection == ECameraProjection::Orthographic;
    FDepthCheckParameters Parameters;
    Parameters.Eye = Place.Location;
    Parameters.HalfHeight = bFlat ? Lens.ViewSize * 0.5f : FMath::Tan(FMath::DegreesToRadians(Lens.FieldOfView) * 0.5f);
    Parameters.Forward = Place.Rotation.RotateVector(FVector::Forward());
    Parameters.Flat = bFlat ? 1u : 0u;
    Parameters.Up = Place.Rotation.RotateVector(FVector::Up());
    Parameters.Allowed = Check->Allowed;
    const FDepthCheckSurface* const Surfaces[] = {&Check->First, &Check->Second, &Check->Third};
    for (int32 Index = 0; Index < 3; ++Index)
    {
        const FVector Normal = Surfaces[Index]->Normal.GetSafeNormal();
        const FDoubleVector Way = FDoubleVector::From(Surfaces[Index]->Point) - FDoubleVector::From(Place.Location);
        Parameters.Planes[Index].Normal = Normal;
        Parameters.Planes[Index].Distance = FVector::DotProduct(Way.ToVector(), Normal);
    }
    return Parameters;
}
