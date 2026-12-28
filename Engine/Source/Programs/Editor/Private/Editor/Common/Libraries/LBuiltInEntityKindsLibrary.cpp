#include "Editor/Common/Libraries/LBuiltInEntityKindsLibrary.h"

#include "Assets/Images/Types/FImage.h"
#include "EditorFramework/EditorRegistries/Registries/MEntityKindRegistry.h"
#include "EditorFramework/Views/Libraries/LBadgesLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CDirectionalLightComponent.h"
#include "World/Components/CPointLightComponent.h"
#include "World/Components/CSkyLightComponent.h"
#include "World/Components/CSpotLightComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Objects/MWorld.h"

/** How long the lines of a selected camera and sun are, in pixels */
static constexpr float FrustumPixels = 80.0f;
static constexpr float SunArrowPixels = 90.0f;

/** The colors of the style */
static const FUIColors& GetColors()
{
    return LUILibrary::GetStyle().Colors;
}

/** A disc with eight rays */
static void PaintSun(FImage& Image)
{
    const FColor Warm = GetColors().EntityLight;
    LBadgesLibrary::Paint(Image, Warm, LBadgesLibrary::Circle(FVector2(0.0f, 0.0f), 3.5f));
    for (int32 Ray = 0; Ray < 8; ++Ray)
    {
        const FVector2 Direction = FVector2::FromAngle(LMathLibrary::Pi * 0.25f * static_cast<float>(Ray));
        LBadgesLibrary::Paint(Image, Warm, LBadgesLibrary::Segment(Direction * 5.5f, Direction * 7.5f, 1.5f));
    }
}

/** A cloud: three round tops on a flat base */
static void PaintSky(FImage& Image)
{
    const FColor Warm = GetColors().EntityLight;
    LBadgesLibrary::Paint(Image, Warm, LBadgesLibrary::Circle(FVector2(-3.5f, 1.0f), 3.0f));
    LBadgesLibrary::Paint(Image, Warm, LBadgesLibrary::Circle(FVector2(0.5f, -1.0f), 4.0f));
    LBadgesLibrary::Paint(Image, Warm, LBadgesLibrary::Circle(FVector2(4.0f, 1.5f), 2.5f));
    LBadgesLibrary::Paint(Image, Warm, LBadgesLibrary::Box(FVector2(-3.5f, 1.0f), FVector2(4.0f, 4.0f)));
}

/** A bulb on a small base */
static void PaintPoint(FImage& Image)
{
    LBadgesLibrary::Paint(Image, GetColors().EntityLight, LBadgesLibrary::Circle(FVector2(0.0f, -1.5f), 4.5f));
    LBadgesLibrary::Paint(Image, GetColors().EntityOther, LBadgesLibrary::Box(FVector2(-2.0f, 3.5f), FVector2(2.0f, 6.0f)));
}

/** A lamp head with its beam widening below */
static void PaintSpot(FImage& Image)
{
    LBadgesLibrary::Paint(Image, GetColors().EntityOther, LBadgesLibrary::Box(FVector2(-2.5f, -6.5f), FVector2(2.5f, -3.0f)));
    LBadgesLibrary::Paint(Image, GetColors().EntityLight,
        LBadgesLibrary::Convex({FVector2(-2.5f, -3.0f), FVector2(2.5f, -3.0f), FVector2(6.0f, 6.0f), FVector2(-6.0f, 6.0f)}));
}

/** A body with a lens in front */
static void PaintCamera(FImage& Image)
{
    const FColor Lens = GetColors().EntityCamera;
    LBadgesLibrary::Paint(Image, Lens, LBadgesLibrary::Outline(LBadgesLibrary::Box(FVector2(-6.0f, -3.5f), FVector2(2.0f, 3.5f)), 0.75f));
    LBadgesLibrary::Paint(Image, Lens, LBadgesLibrary::Convex({FVector2(2.0f, 0.0f), FVector2(6.5f, -3.0f), FVector2(6.5f, 3.0f)}));
}

/** An arrow the way the light of a sun travels */
static void AddSunLines(FEntity /*Entity*/, const FTransform& World, const FEntityLines& Out)
{
    const FVector Forward = World.Rotation.RotateVector(FVector::Forward());
    const FVector Right = World.Rotation.RotateVector(FVector::Right());
    const FVector Up = World.Rotation.RotateVector(FVector::Up());
    const float Length = SunArrowPixels * Out.PixelSize;
    const FVector Tip = World.Location + Forward * Length;
    const float Head = Length * 0.15f;
    Out.AddLine(World.Location, Tip);
    for (const FVector& Side : {Right, Right * -1.0f, Up, Up * -1.0f})
    {
        Out.AddLine(Tip, Tip - Forward * Head + Side * (Head * 0.5f));
    }
}

/** What a camera with perspective sees: lines from the eye to the corners of a 16:9 picture, with the near frame thin */
static void AddCameraLines(FEntity Entity, const FTransform& World, const FEntityLines& Out)
{
    const CCameraComponent& Lens = Entity.GetComponent<CCameraComponent>();
    if (Lens.Projection != ECameraProjection::Perspective)
    {
        return;
    }
    const FVector Forward = World.Rotation.RotateVector(FVector::Forward());
    const FVector Right = World.Rotation.RotateVector(FVector::Right());
    const FVector Up = World.Rotation.RotateVector(FVector::Up());
    const float HalfHeight = LMathLibrary::Tan(LMathLibrary::DegreesToRadians(Lens.FieldOfView) * 0.5f);
    const float HalfWidth = HalfHeight * 16.0f / 9.0f;
    const float Near = Lens.NearClip;
    const float Far = LMathLibrary::Max(FrustumPixels * Out.PixelSize, Near * 2.0f);
    const auto Corner = [&World, &Forward, &Right, &Up, HalfWidth, HalfHeight](float Distance, float Across, float Above)
    {
        return World.Location + Forward * Distance + Right * (Across * HalfWidth * Distance) + Up * (Above * HalfHeight * Distance);
    };
    static constexpr float Signs[4][2] = {{-1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, -1.0f}, {-1.0f, -1.0f}};
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const int32 Next = (Index + 1) % 4;
        Out.AddLine(World.Location, Corner(Far, Signs[Index][0], Signs[Index][1]), true);
        Out.AddLine(Corner(Far, Signs[Index][0], Signs[Index][1]), Corner(Far, Signs[Next][0], Signs[Next][1]));
        Out.AddLine(Corner(Near, Signs[Index][0], Signs[Index][1]), Corner(Near, Signs[Next][0], Signs[Next][1]), true);
    }

    // A small roof on the far frame's top edge shows which way is up
    const FVector RoofTop = Corner(Far, 0.0f, 1.0f) + Up * (HalfHeight * Far * 0.35f);
    Out.AddLine(Corner(Far, -0.3f, 1.0f), RoofTop);
    Out.AddLine(RoofTop, Corner(Far, 0.3f, 1.0f));
}

/** The kind of the lights with ComponentType, which Place Here has as Label */
template <typename ComponentType>
static FEntityKindDesc MakeLight(int32 Order, void (*PaintBadge)(FImage&), FStringView Label, FStringView Name, const FQuat& Rotation = FQuat::Identity())
{
    FEntityKindDesc Light = FEntityKindDesc::Of<ComponentType>("Light", Order);
    Light.Color = &FUIColors::EntityLight;
    Light.PaintBadge = PaintBadge;
    Light.Placing = FEntityPlacing(Label, "Light", Name, Rotation);
    return Light;
}

void LBuiltInEntityKindsLibrary::Register(MEntityKindRegistry& Kinds)
{
    // A new sun shines down from the side, and a new spot straight down
    FEntityKindDesc Sun = MakeLight<CDirectionalLightComponent>(10, &PaintSun, "Directional Light", "Sun", FQuat(0.0f, 0.4226f, 0.0f, 0.9063f));
    Sun.AddLines = &AddSunLines;
    Kinds.Register(MoveTemp(Sun));
    Kinds.Register(MakeLight<CSkyLightComponent>(11, &PaintSky, "Sky Light", "Sky Light"));
    Kinds.Register(MakeLight<CPointLightComponent>(12, &PaintPoint, "Point Light", "Lamp"));
    Kinds.Register(MakeLight<CSpotLightComponent>(13, &PaintSpot, "Spot Light", "Spot", FQuat(0.0f, 0.7071f, 0.0f, 0.7071f)));

    FEntityKindDesc Camera = FEntityKindDesc::Of<CCameraComponent>("Camera", 20);
    Camera.Icon = EUIIcon::Map;
    Camera.Color = &FUIColors::EntityCamera;
    Camera.PaintBadge = &PaintCamera;
    Camera.AddLines = &AddCameraLines;
    Camera.Placing = FEntityPlacing("Camera", "", "Camera");
    Kinds.Register(MoveTemp(Camera));

    FEntityKindDesc Mesh = FEntityKindDesc::Of<CStaticMeshComponent>("Mesh", 40);
    Mesh.Color = &FUIColors::TypeMesh;
    Mesh.bShows = true;
    Kinds.Register(MoveTemp(Mesh));

    FEntityKindDesc Sprite = FEntityKindDesc::Of<CSpriteComponent>("Sprite", 60);
    Sprite.Icon = EUIIcon::Image;
    Sprite.bShows = true;
    Sprite.Placing = FEntityPlacing("Sprite", "", "Sprite");
    Kinds.Register(MoveTemp(Sprite));
}
