#include "Physics3D/Libraries/LPhysics3DDebugLibrary.h"

#include "Assets/Images/Types/FGrayImage.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Components/CJoint3DComponent.h"
#include "Physics3D/Libraries/LBox3DLibrary.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Libraries/LDebugLinesLibrary.h"
#include "World/Debug/Libraries/LDrawDebugLibrary.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Objects/MWorld.h"

#include <box3d/box3d.h>

/** The most lines a height field's grid draws across it each way */
static constexpr int32 MaxFieldLines = 32;

/** The most triangles a mesh's collision draws; past it, an even share of them */
static constexpr int32 MaxMeshTriangles = 2000;

/** How far made collision is darkened toward black, so authored collision stands out */
static constexpr float MadeDimming = 0.45f;

/** How far apart the hues of consecutive layers are, in degrees, so neighbors differ most */
static constexpr int32 LayerHueStep = 137;

/** How long a contact stays drawn, in seconds, so a bump that lasts one step can be seen */
static constexpr float ContactDrawTime = 0.5f;

/** How far a hinge's axis is drawn each way from its joint, in centimeters */
static constexpr float JointAxisLength = 40.0f;

void LPhysics3DDebugLibrary::AddColliderShapes(const SDebugDrawSubsystem& Debug, MWorld& World, float Alpha, TArray<FDebugShape>& Out)
{
    if (!Debug.IsShown(MDebugCategoryRegistry::Colliders) && !Debug.IsShown(MDebugCategoryRegistry::Bodies) && !Debug.IsShown(MDebugCategoryRegistry::Triggers))
    {
        return;
    }
    const SPhysics3DSubsystem* const Physics = World.FindSubsystem<SPhysics3DSubsystem>();
    World.Each<CCollider3DComponent, CTransformComponent>(
        [&Debug, Alpha, &Out, Physics](
            FEntity Entity, const CCollider3DComponent& Collider, const CTransformComponent& Transform)
    {
        AddCollider(
            Debug, Physics, Entity, Collider, FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha), Out);
    });

    // Each joint as a line to the body it holds on to, and a hinge's axis through it
    const FDebugCategory* const Moving = Debug.FindCategory(MDebugCategoryRegistry::Bodies);
    if (!Debug.IsShown(MDebugCategoryRegistry::Bodies) || Moving == nullptr)
    {
        return;
    }
    World.Each<CJoint3DComponent, CTransformComponent>(
        [&World, Alpha, &Out, Moving](
            FEntity Entity, const CJoint3DComponent& Joint, const CTransformComponent& Transform)
    {
        if (Entity.IsActive())
        {
            AddJoint(World, Entity, Joint, Transform, Alpha, Moving->Color, Out);
        }
    });
}

void LPhysics3DDebugLibrary::AddCollider(const SDebugDrawSubsystem& Debug, const SPhysics3DSubsystem* Physics, FEntity Entity,
    const CCollider3DComponent& Collider, const FTransform& Blended, TArray<FDebugShape>& Out)
{
    // A sensor is a trigger; a collider with a body that moves is a moving body; any other is static
    const CBody3DComponent* const Body = Entity.FindComponent<CBody3DComponent>();
    const bool bMoving =
        Body != nullptr && Body->Type != EBody3DType::Static && Collider.Shape != ECollider3DShape::HeightField;
    const FStringView Category = Collider.bSensor ? MDebugCategoryRegistry::Triggers : (bMoving ? MDebugCategoryRegistry::Bodies : MDebugCategoryRegistry::Colliders);
    const FDebugCategory* const Found = Debug.FindCategory(Category);
    if (!Debug.IsShown(Category) || Found == nullptr || !Entity.IsActive())
    {
        return;
    }

    // The shape turns and scales with the entity: X along its forward axis, Y to its right, Z up
    const FQuat Rotation = Blended.Rotation;
    const CCollider3DComponent Scaled = SPhysics3DSubsystem::GetScaledCollider(Collider, Blended.Scale);
    const FVector Center = Blended.Location + Rotation.RotateVector(Scaled.Offset);
    const FColor Color = GetLayerColor(Physics, Collider.Layer, Found->Color);
    switch (Collider.Shape)
    {
    case ECollider3DShape::Sphere: LDebugLinesLibrary::AddSphere(Out, Color, Center, Rotation, Scaled.Radius); return;
    case ECollider3DShape::Box:    LDebugLinesLibrary::AddBox(Out, Color, Center, Scaled.Size, Rotation); return;
    case ECollider3DShape::Capsule:
    {
        const FVector Reach =
            Rotation.RotateVector(FVector::Up()) * LMathLibrary::Max(Scaled.Height * 0.5f - Scaled.Radius, 0.0f);
        LDebugLinesLibrary::AddCapsule(Out, Color, Center - Reach, Center + Reach, Rotation, Scaled.Radius);
        return;
    }
    case ECollider3DShape::Mesh:
        if (Physics != nullptr)
        {
            AddMeshCollision(*Physics, Entity, Blended, Color, Out);
        }
        return;
    case ECollider3DShape::HeightField: AddHeightField(Physics, Scaled, Blended, Color, Out); return;
    }
}

void LPhysics3DDebugLibrary::AddJoint(MWorld& World, FEntity Entity, const CJoint3DComponent& Joint,
    const CTransformComponent& Transform, float Alpha, FColor Color, TArray<FDebugShape>& Out)
{
    const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
    const FEntity Other = Joint.Other.IsSet() ? Joint.Other.Resolve(World) : Entity.GetParent();
    if (const CTransformComponent* const OtherTransform = Other.IsValid() ? Other.FindComponent<CTransformComponent>() : nullptr)
    {
        LDebugLinesLibrary::AddLine(Out, Color, Blended.Location,
            FTransform::Blend(OtherTransform->PreviousWorld, OtherTransform->World, Alpha).Location);
    }
    if (Joint.Type != EJoint3DType::Hinge)
    {
        return;
    }

    // A small ring around the axis shows the way it turns about
    const FVector Direction =
        Blended.Rotation.RotateVector(Joint.Axis.IsNearlyZero() ? FVector::Up() : Joint.Axis.GetSafeNormal());
    const FVector Side =
        FVector::CrossProduct(Direction, LMathLibrary::Abs(Direction.Z) > 0.9f ? FVector::Forward() : FVector::Up())
            .GetSafeNormal();
    LDebugLinesLibrary::AddLine(Out, Color, Blended.Location - Direction * JointAxisLength, Blended.Location + Direction * JointAxisLength);
    LDebugLinesLibrary::AddCircle(Out, Color, Blended.Location, Side, FVector::CrossProduct(Direction, Side), JointAxisLength * 0.25f);
}

FColor LPhysics3DDebugLibrary::GetLayerColor(const SPhysics3DSubsystem* Physics, FStringView Layer, FColor Base)
{
    // Each layer but Default gets its own hue, half mixed into the category color
    const uint64 Mask = Physics != nullptr ? Physics->GetLayerMask(Layer) : 0;
    if (Mask <= 1)
    {
        return Base;
    }
    const int32 Index = LMathLibrary::CountTrailingZeros(Mask);
    const float Hue = static_cast<float>((Index * LayerHueStep) % 360);
    return FColor::Lerp(Base, FColor::FromHsv(Hue, 0.75f, 1.0f), 0.5f);
}

void LPhysics3DDebugLibrary::AddHull(TArray<FDebugShape>& Out, FColor Color, const b3HullData& Hull, const FTransform& Where)
{
    // A half-edge and its twin are the same edge
    const b3Vec3* const Points = b3GetHullPoints(&Hull);
    const b3HullHalfEdge* const Edges = b3GetHullEdges(&Hull);
    for (int32 Edge = 0; Edge < Hull.edgeCount; ++Edge)
    {
        if (Edge < Edges[Edge].twin)
        {
            LDebugLinesLibrary::AddLine(Out, Color, Where.TransformPosition(LBox3DLibrary::FromMeters(Points[Edges[Edge].origin])),
                Where.TransformPosition(LBox3DLibrary::FromMeters(Points[Edges[Edges[Edge].twin].origin])));
        }
    }
}

void LPhysics3DDebugLibrary::AddMeshCollision(
    const SPhysics3DSubsystem& Physics, FEntity Entity, const FTransform& Where, FColor Color, TArray<FDebugShape>& Out)
{
    // The shapes the body has, already scaled, so they are placed without the scale
    const uint64 BodyId = Physics.FindBodyId(Entity);
    if (BodyId == 0)
    {
        return;
    }
    const FColor Drawn = Physics.HasArtCollision(Entity) ? Color : FColor::Lerp(Color, FColor::Black(), MadeDimming);
    FTransform Placed;
    Placed.Location = Where.Location;
    Placed.Rotation = Where.Rotation;
    for (const b3ShapeId Shape : LBox3DLibrary::GetShapes(b3LoadBodyId(BodyId)))
    {
        AddShape(Out, Drawn, b3StoreShapeId(Shape), Placed);
    }
}

void LPhysics3DDebugLibrary::AddShape(TArray<FDebugShape>& Out, FColor Color, uint64 ShapeId, const FTransform& Where)
{
    const b3ShapeId Shape = b3LoadShapeId(ShapeId);
    switch (b3Shape_GetType(Shape))
    {
    case b3_sphereShape:
    {
        const b3Sphere Sphere = b3Shape_GetSphere(Shape);
        const FVector Center = Where.TransformPosition(LBox3DLibrary::FromMeters(Sphere.center));
        LDebugLinesLibrary::AddSphere(Out, Color, Center, Where.Rotation, LBox3DLibrary::FromMeters(Sphere.radius));
        return;
    }
    case b3_capsuleShape:
    {
        const b3Capsule Capsule = b3Shape_GetCapsule(Shape);
        const FVector Start = Where.TransformPosition(LBox3DLibrary::FromMeters(Capsule.center1));
        const FVector End = Where.TransformPosition(LBox3DLibrary::FromMeters(Capsule.center2));
        LDebugLinesLibrary::AddCapsule(Out, Color, Start, End, Where.Rotation, LBox3DLibrary::FromMeters(Capsule.radius));
        return;
    }
    case b3_hullShape:
    {
        AddHull(Out, Color, *b3Shape_GetHull(Shape), Where);
        return;
    }
    case b3_meshShape:
    {
        // A mesh of many triangles shows an even share of them
        const b3Mesh Mesh = b3Shape_GetMesh(Shape);
        const b3Vec3* const Corners = b3GetMeshVertices(Mesh.data);
        const b3MeshTriangle* const Triangles = b3GetMeshTriangles(Mesh.data);
        const FVector Scale = LBox3DLibrary::FromDirection(Mesh.scale);
        const auto Corner = [&Where, Corners, Scale](int32 Index)
        {
            return Where.TransformPosition(LBox3DLibrary::FromMeters(Corners[Index]) * Scale);
        };
        const int32 Step = LMathLibrary::Max(Mesh.data->triangleCount / MaxMeshTriangles, 1);
        for (int32 Index = 0; Index < Mesh.data->triangleCount; Index += Step)
        {
            const FVector A = Corner(Triangles[Index].index1);
            const FVector B = Corner(Triangles[Index].index2);
            const FVector C = Corner(Triangles[Index].index3);
            LDebugLinesLibrary::AddTriangle(Out, Color, A, B, C);
        }
        return;
    }
    default: return;
    }
}

void LPhysics3DDebugLibrary::AddMeshDataCollision(
    const FMeshData& Mesh, const FTransform& Where, FColor Color, TArray<FDebugShape>& Out)
{
    // The art's pieces: each triangle's edges, at its node; flags say which parts have their own
    TArray<uint8> Pieced;
    Pieced.SetNum(Mesh.Parts.Num() + 1);
    for (const FMeshCollision& Piece : Mesh.Collision)
    {
        if (!Piece.Points.IsEmpty() && Pieced.IsValidIndex(Piece.Part + 1))
        {
            Pieced[Piece.Part + 1] = 1;
        }
        const FTransform Node = LMeshesLibrary::GetNodeTransform(Mesh, Piece.Node);
        for (int32 Index = 0; Index + 2 < Piece.Points.Num(); Index += 3)
        {
            const FVector A = Where.TransformPosition(Node.TransformPosition(Piece.Points[Index]));
            const FVector B = Where.TransformPosition(Node.TransformPosition(Piece.Points[Index + 1]));
            const FVector C = Where.TransformPosition(Node.TransformPosition(Piece.Points[Index + 2]));
            LDebugLinesLibrary::AddTriangle(Out, Color, A, B, C);
        }
    }

    // The body and each part without own pieces: the full mesh's triangles, dimmer
    const auto IsMade = [&Pieced](const FMeshSection& Section)
    {
        return Pieced.IsValidIndex(Section.Part + 1) && Pieced[Section.Part + 1] == 0;
    };
    const FColor Made = FColor::Lerp(Color, FColor::Black(), MadeDimming);
    int32 Count = 0;
    for (const FMeshSection& Section : Mesh.Sections)
    {
        Count += IsMade(Section) ? static_cast<int32>(Section.IndexCount / 3) : 0;
    }
    const int32 Step = LMathLibrary::Max(Count / MaxMeshTriangles, 1);
    for (const FMeshSection& Section : Mesh.Sections)
    {
        if (!IsMade(Section))
        {
            continue;
        }
        const FTransform Space =
            Section.Part >= 0 ? LMeshesLibrary::GetNodeTransform(Mesh, Mesh.Parts[Section.Part].Node) : FTransform();
        for (int32 Triangle = 0; Triangle < static_cast<int32>(Section.IndexCount / 3); Triangle += Step)
        {
            const int32 First = static_cast<int32>(Section.FirstIndex) + Triangle * 3;
            const FVector A = Where.TransformPosition(
                Space.TransformPosition(Mesh.Vertices[static_cast<int32>(Mesh.Indices[First])].Position));
            const FVector B = Where.TransformPosition(
                Space.TransformPosition(Mesh.Vertices[static_cast<int32>(Mesh.Indices[First + 1])].Position));
            const FVector C = Where.TransformPosition(
                Space.TransformPosition(Mesh.Vertices[static_cast<int32>(Mesh.Indices[First + 2])].Position));
            LDebugLinesLibrary::AddTriangle(Out, Made, A, B, C);
        }
    }
}

void LPhysics3DDebugLibrary::AddHeightField(const SPhysics3DSubsystem* Physics, const CCollider3DComponent& Collider,
    const FTransform& Where, FColor Color, TArray<FDebugShape>& Out)
{
    // The field spans Size around the entity, with the image's rows toward +X and each row toward -Y
    const FGrayImage* const Map = Physics != nullptr ? Physics->FindHeightMap(Collider.HeightMap) : nullptr;
    const float Lowest = Collider.HeightRange.X;
    const float Highest = Collider.HeightRange.Y;
    if (Map == nullptr || Map->Height < 2 || Map->Width < 2 || Highest <= Lowest)
    {
        const FVector Size = FVector(Collider.Size.X, Collider.Size.Y, LMathLibrary::Max(Highest - Lowest, 0.0f));
        LDebugLinesLibrary::AddBox(Out, Color,
            Where.Location + Where.Rotation.RotateVector(Collider.Offset + FVector::Up() * ((Lowest + Highest) * 0.5f)),
            Size, Where.Rotation);
        return;
    }
    const FVector2 Cell = FVector2(Collider.Size.X / static_cast<float>(Map->Height - 1), Collider.Size.Y / static_cast<float>(Map->Width - 1));
    const auto PointAt = [&Collider, &Where, Map, Cell](int32 Row, int32 Column)
    {
        const float Height = Map->GetHeight(Column, Row, Collider.HeightRange);
        return Where.Location
            + Where.Rotation.RotateVector(Collider.Offset
                + FVector(-Collider.Size.X * 0.5f + Cell.X * static_cast<float>(Row),
                    Collider.Size.Y * 0.5f - Cell.Y * static_cast<float>(Column), Height));
    };
    // A line leaves out the steps that start in a hole
    const auto IsHole = [Map](int32 Row, int32 Column)
    {
        return Map->IsHole(LMathLibrary::Min(Column, Map->Width - 2), LMathLibrary::Min(Row, Map->Height - 2));
    };
    const int32 RowStep = LMathLibrary::Max((Map->Height - 1) / MaxFieldLines, 1);
    const int32 ColumnStep = LMathLibrary::Max((Map->Width - 1) / MaxFieldLines, 1);
    for (int32 Row = 0; Row < Map->Height; Row += RowStep)
    {
        for (int32 Column = 0; Column + ColumnStep < Map->Width; Column += ColumnStep)
        {
            if (!IsHole(Row, Column))
            {
                LDebugLinesLibrary::AddLine(Out, Color, PointAt(Row, Column), PointAt(Row, Column + ColumnStep));
            }
        }
    }
    for (int32 Column = 0; Column < Map->Width; Column += ColumnStep)
    {
        for (int32 Row = 0; Row + RowStep < Map->Height; Row += RowStep)
        {
            if (!IsHole(Row, Column))
            {
                LDebugLinesLibrary::AddLine(Out, Color, PointAt(Row, Column), PointAt(Row + RowStep, Column));
            }
        }
    }
}

void LPhysics3DDebugLibrary::DrawContact(MWorld& World, const FContact3D& Contact)
{
    FDebugStyle Style;
    Style.Category = MDebugCategoryRegistry::Contacts;
    Style.Seconds = ContactDrawTime;
    LDrawDebugLibrary::Arrow(World, Contact.Point, Contact.Point + Contact.Normal * 30.0f, Style);
    LDrawDebugLibrary::Point(World, Contact.Point, Style);
}

void LPhysics3DDebugLibrary::DrawVelocity(MWorld& World, const FVector& Location, const FVector& Velocity)
{
    FDebugStyle Style;
    Style.Category = MDebugCategoryRegistry::Velocities;
    LDrawDebugLibrary::Arrow(World, Location, Location + Velocity * 0.25f, Style);
}
