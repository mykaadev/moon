#include "Sandbox/PostProcesses/Libraries/LDepthCheckLibrary.h"

#include "Core/Math/Types/FDoubleVector.h"
#include "Rendering/Libraries/LShaderLayoutLibrary.h"
#include "Rendering/Registries/MPostProcessRegistry.h"
#include "Sandbox/PostProcesses/Types/DepthCheckTypes.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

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
static_assert(LShaderLayoutLibrary::Matches<FDepthCheckPlane>(DepthCheckLayout, "FDepthCheckPlane"));
static_assert(LShaderLayoutLibrary::Matches<FDepthCheckParameters>(DepthCheckLayout, "FDepthCheckParameters"));
static_assert(sizeof(FDepthCheckParameters) == FPostProcessParameters::MaxBytes, "The check uses every byte a pass has.");

void LDepthCheckLibrary::Register(MPostProcessRegistry& PostProcesses)
{
    const auto Gather = [](MWorld&, FEntity Camera, FPostProcessParameters& Out)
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

TOptional<FDepthCheckParameters> LDepthCheckLibrary::GetParameters(FEntity Camera)
{
    const CDepthCheckComponent* const Check = Camera.FindComponent<CDepthCheckComponent>();
    if (Check == nullptr)
    {
        return {};
    }
    const FTransform& Place = Camera.GetComponent<CTransformComponent>().World;
    const CCameraComponent& Lens = Camera.GetComponent<CCameraComponent>();
    const bool bFlat = Lens.Projection == ECameraProjection::Orthographic;
    FDepthCheckParameters Parameters;
    Parameters.Eye = Place.Location;
    Parameters.HalfHeight = bFlat ? Lens.ViewSize * 0.5f : LMathLibrary::Tan(LMathLibrary::DegreesToRadians(Lens.FieldOfView) * 0.5f);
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
