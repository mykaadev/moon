#include "Physics3D/Debug/FPhysics3DDebug.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Images/Data/FGrayImage.h"
#include "Meshes/Data/FMeshData.h"
#include "Meshes/Library/FMeshes.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Physics3D/Library/FBox3D.h"
#include "Physics3D/MPhysics3D.h"
#include "World/MWorld.h"

#include <box3d/box3d.h>

/** The straight pieces a circle is drawn with */
static constexpr int32 CircleSegments = 24;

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

void FPhysics3DDebug::AddCategories(MDebugDraw& Debug)
{
    Debug.AddCategory({.Name = FString(Colliders),
        .Label = "Static Colliders",
        .Group = "Physics",
        .Color = FColor::FromHex(0x7DCB9A)});
    Debug.AddCategory(
        {.Name = FString(Bodies), .Label = "Moving Bodies", .Group = "Physics", .Color = FColor::FromHex(0x86A9F4)});
    Debug.AddCategory(
        {.Name = FString(Triggers), .Label = "Triggers", .Group = "Physics", .Color = FColor::FromHex(0xE6B061)});
    Debug.AddCategory(
        {.Name = FString(Contacts), .Label = "Contacts", .Group = "Physics", .Color = FColor::FromHex(0xEE7D86)});
    Debug.AddCategory(
        {.Name = FString(Velocities), .Label = "Velocities", .Group = "Physics", .Color = FColor::FromHex(0xC2A6F4)});
}

void FPhysics3DDebug::AddSphere(
    TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FQuat& Rotation, float Radius)
{
    const FVector Forward = Rotation.RotateVector(FVector::Forward());
    const FVector Right = Rotation.RotateVector(FVector::Right());
    const FVector Up = Rotation.RotateVector(FVector::Up());
    AddCircle(Out, Color, Center, Forward, Right, Radius);
    AddCircle(Out, Color, Center, Forward, Up, Radius);
    AddCircle(Out, Color, Center, Right, Up, Radius);
}

void FPhysics3DDebug::AddCapsule(TArray<FDebugShape>& Out, FColor Color, const FVector& Start, const FVector& End,
    const FQuat& Rotation, float Radius)
{
    AddSphere(Out, Color, Start, Rotation, Radius);
    if (Start == End)
    {
        return;
    }
    AddSphere(Out, Color, End, Rotation, Radius);

    // Four lines along the sides, square to the capsule's axis
    const FVector Along = (End - Start).GetSafeNormal();
    const FVector Up = Rotation.RotateVector(FVector::Up());
    const FVector Forward = Rotation.RotateVector(FVector::Forward());
    const FVector Side = FMath::Abs(FVector::DotProduct(Along, Up)) < 0.9f
        ? FVector::CrossProduct(Along, Up).GetSafeNormal()
        : FVector::CrossProduct(Along, Forward).GetSafeNormal();
    const FVector Other = FVector::CrossProduct(Along, Side);
    for (const FVector Offset : {Side, -Side, Other, -Other})
    {
        AddLine(Out, Color, Start + Offset * Radius, End + Offset * Radius);
    }
}

void FPhysics3DDebug::AddLine(TArray<FDebugShape>& Out, FColor Color, const FVector& From, const FVector& To)
{
    FDebugShape Shape;
    Shape.Kind = EDebugShape::Line3D;
    Shape.From = From;
    Shape.To = To;
    Shape.Color = Color;
    Out.Add(Shape);
}

void FPhysics3DDebug::AddCircle(
    TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& A, const FVector& B, float Radius)
{
    FVector Last = Center + A * Radius;
    for (int32 Segment = 1; Segment <= CircleSegments; ++Segment)
    {
        const float Angle = 2.0f * FMath::Pi * static_cast<float>(Segment) / static_cast<float>(CircleSegments);
        const FVector Next = Center + (A * FMath::Cos(Angle) + B * FMath::Sin(Angle)) * Radius;
        AddLine(Out, Color, Last, Next);
        Last = Next;
    }
}

void FPhysics3DDebug::AddBox(
    TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& Size, const FQuat& Rotation)
{
    // Corner I has the high side along X when bit 0 is set, along Y for bit 1, along Z for bit 2;
    // an edge joins two corners that differ in one bit
    TStaticArray<FVector, 8> Corners;
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        Corners[Corner] = Center + Rotation.RotateVector((Size * 0.5f).GetBoxCorner(Corner));
    }
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        for (const int32 Bit : {1, 2, 4})
        {
            if ((Corner & Bit) == 0)
            {
                AddLine(Out, Color, Corners[Corner], Corners[Corner | Bit]);
            }
        }
    }
}

void FPhysics3DDebug::AddColliderShapes(const MDebugDraw& Debug, MWorld& World, float Alpha, TArray<FDebugShape>& Out)
{
    if (!Debug.IsShown(Colliders) && !Debug.IsShown(Bodies) && !Debug.IsShown(Triggers))
    {
        return;
    }
    const MPhysics3D* const Physics = World.GetSubsystem<MPhysics3D>();
    World.Each<FCollider3DComponent, FTransformComponent>(
        [&Debug, Alpha, &Out, Physics](
            MEntity Entity, const FCollider3DComponent& Collider, const FTransformComponent& Transform)
    {
        AddCollider(
            Debug, Physics, Entity, Collider, FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha), Out);
    });

    // Each joint as a line to the body it holds on to, and a hinge's axis through it
    const FDebugCategory* const Moving = Debug.FindCategory(Bodies);
    if (!Debug.IsShown(Bodies) || Moving == nullptr)
    {
        return;
    }
    World.Each<FJoint3DComponent, FTransformComponent>(
        [&World, Alpha, &Out, Moving](
            MEntity Entity, const FJoint3DComponent& Joint, const FTransformComponent& Transform)
    {
        if (Entity.IsActive())
        {
            AddJoint(World, Entity, Joint, Transform, Alpha, Moving->Color, Out);
        }
    });
}

void FPhysics3DDebug::AddCollider(const MDebugDraw& Debug, const MPhysics3D* Physics, MEntity Entity,
    const FCollider3DComponent& Collider, const FTransform& Blended, TArray<FDebugShape>& Out)
{
    // A sensor is a trigger; a collider with a body that moves is a moving body; any other is static
    const FBody3DComponent* const Body = Entity.Find<FBody3DComponent>();
    const bool bMoving =
        Body != nullptr && Body->Type != EBody3DType::Static && Collider.Shape != ECollider3DShape::HeightField;
    const FStringView Category = Collider.bSensor ? Triggers : (bMoving ? Bodies : Colliders);
    const FDebugCategory* const Found = Debug.FindCategory(Category);
    if (!Debug.IsShown(Category) || Found == nullptr || !Entity.IsActive())
    {
        return;
    }

    // The shape turns and scales with the entity: X along its forward axis, Y to its right, Z up
    const FQuat Rotation = Blended.Rotation;
    const FCollider3DComponent Scaled = FBox3D::GetScaledCollider(Collider, Blended.Scale);
    const FVector Center = Blended.Location + Rotation.RotateVector(Scaled.Offset);
    const FColor Color = GetLayerColor(Physics, Collider.Layer, Found->Color);
    switch (Collider.Shape)
    {
    case ECollider3DShape::Sphere: AddSphere(Out, Color, Center, Rotation, Scaled.Radius); return;
    case ECollider3DShape::Box:    AddBox(Out, Color, Center, Scaled.Size, Rotation); return;
    case ECollider3DShape::Capsule:
    {
        const FVector Reach =
            Rotation.RotateVector(FVector::Up()) * FMath::Max(Scaled.Height * 0.5f - Scaled.Radius, 0.0f);
        AddCapsule(Out, Color, Center - Reach, Center + Reach, Rotation, Scaled.Radius);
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

void FPhysics3DDebug::AddJoint(MWorld& World, MEntity Entity, const FJoint3DComponent& Joint,
    const FTransformComponent& Transform, float Alpha, FColor Color, TArray<FDebugShape>& Out)
{
    const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
    const MEntity Other = Joint.Other.IsSet() ? Joint.Other.Resolve(World) : Entity.GetParent();
    if (const FTransformComponent* const OtherTransform = Other.IsValid() ? Other.Find<FTransformComponent>() : nullptr)
    {
        AddLine(Out, Color, Blended.Location,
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
        FVector::CrossProduct(Direction, FMath::Abs(Direction.Z) > 0.9f ? FVector::Forward() : FVector::Up())
            .GetSafeNormal();
    AddLine(Out, Color, Blended.Location - Direction * JointAxisLength, Blended.Location + Direction * JointAxisLength);
    AddCircle(Out, Color, Blended.Location, Side, FVector::CrossProduct(Direction, Side), JointAxisLength * 0.25f);
}

FColor FPhysics3DDebug::GetLayerColor(const MPhysics3D* Physics, FStringView Layer, FColor Base)
{
    // Each layer but Default gets its own hue, half mixed into the category's color so static, moving and trigger stay apart
    const uint64 Mask = Physics != nullptr ? Physics->GetLayerMask(Layer) : 0;
    if (Mask <= 1)
    {
        return Base;
    }
    const int32 Index = FMath::CountTrailingZeros(Mask);
    const float Hue = static_cast<float>((Index * LayerHueStep) % 360);
    return FColor::Lerp(Base, FColor::FromHsv(Hue, 0.75f, 1.0f), 0.5f);
}

void FPhysics3DDebug::AddHull(TArray<FDebugShape>& Out, FColor Color, const b3HullData& Hull, const FTransform& Where)
{
    // A half-edge and its twin are the same edge
    const b3Vec3* const Points = b3GetHullPoints(&Hull);
    const b3HullHalfEdge* const Edges = b3GetHullEdges(&Hull);
    for (int32 Edge = 0; Edge < Hull.edgeCount; ++Edge)
    {
        if (Edge < Edges[Edge].twin)
        {
            AddLine(Out, Color, Where.TransformPosition(FBox3D::FromMeters(Points[Edges[Edge].origin])),
                Where.TransformPosition(FBox3D::FromMeters(Points[Edges[Edges[Edge].twin].origin])));
        }
    }
}

void FPhysics3DDebug::AddMeshCollision(
    const MPhysics3D& Physics, MEntity Entity, const FTransform& Where, FColor Color, TArray<FDebugShape>& Out)
{
    // The shapes the body has, already scaled, so they are placed without the scale
    const uint64 BodyId = Physics.FindBodyId(Entity);
    if (BodyId == 0)
    {
        return;
    }
    const FColor Drawn = Physics.HasArtCollision(Entity) ? Color : FColor::Lerp(Color, FColor::Black(), MadeDimming);
    const FTransform Placed{.Location = Where.Location, .Rotation = Where.Rotation};
    for (const b3ShapeId Shape : FBox3D::GetShapes(b3LoadBodyId(BodyId)))
    {
        AddShape(Out, Drawn, b3StoreShapeId(Shape), Placed);
    }
}

void FPhysics3DDebug::AddShape(TArray<FDebugShape>& Out, FColor Color, uint64 ShapeId, const FTransform& Where)
{
    const b3ShapeId Shape = b3LoadShapeId(ShapeId);
    switch (b3Shape_GetType(Shape))
    {
    case b3_sphereShape:
    {
        const b3Sphere Sphere = b3Shape_GetSphere(Shape);
        const FVector Center = Where.TransformPosition(FBox3D::FromMeters(Sphere.center));
        AddSphere(Out, Color, Center, Where.Rotation, FBox3D::FromMeters(Sphere.radius));
        return;
    }
    case b3_capsuleShape:
    {
        const b3Capsule Capsule = b3Shape_GetCapsule(Shape);
        const FVector Start = Where.TransformPosition(FBox3D::FromMeters(Capsule.center1));
        const FVector End = Where.TransformPosition(FBox3D::FromMeters(Capsule.center2));
        AddCapsule(Out, Color, Start, End, Where.Rotation, FBox3D::FromMeters(Capsule.radius));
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
        const FVector Scale = FBox3D::FromDirection(Mesh.scale);
        const auto Corner = [&Where, Corners, Scale](int32 Index)
        {
            return Where.TransformPosition(FBox3D::FromMeters(Corners[Index]) * Scale);
        };
        const int32 Step = FMath::Max(Mesh.data->triangleCount / MaxMeshTriangles, 1);
        for (int32 Index = 0; Index < Mesh.data->triangleCount; Index += Step)
        {
            const FVector A = Corner(Triangles[Index].index1);
            const FVector B = Corner(Triangles[Index].index2);
            const FVector C = Corner(Triangles[Index].index3);
            AddLine(Out, Color, A, B);
            AddLine(Out, Color, B, C);
            AddLine(Out, Color, C, A);
        }
        return;
    }
    default: return;
    }
}

void FPhysics3DDebug::AddMeshDataCollision(
    const FMeshData& Mesh, const FTransform& Where, FColor Color, TArray<FDebugShape>& Out)
{
    // The art's pieces: each triangle's edges, at its node; one flag for the body, then one for each part, says whether it has its own
    TArray<uint8> Pieced;
    Pieced.SetNum(Mesh.Parts.Num() + 1);
    for (const FMeshCollision& Piece : Mesh.Collision)
    {
        if (!Piece.Points.IsEmpty() && Pieced.IsValidIndex(Piece.Part + 1))
        {
            Pieced[Piece.Part + 1] = 1;
        }
        const FTransform Node = FMeshes::GetNodeTransform(Mesh, Piece.Node);
        for (int32 Index = 0; Index + 2 < Piece.Points.Num(); Index += 3)
        {
            const FVector A = Where.TransformPosition(Node.TransformPosition(Piece.Points[Index]));
            const FVector B = Where.TransformPosition(Node.TransformPosition(Piece.Points[Index + 1]));
            const FVector C = Where.TransformPosition(Node.TransformPosition(Piece.Points[Index + 2]));
            AddLine(Out, Color, A, B);
            AddLine(Out, Color, B, C);
            AddLine(Out, Color, C, A);
        }
    }

    // The body and each part without pieces of their own: the full mesh's triangles, dimmer, a part's placed by its node
    const auto IsMade = [&Pieced](const FMeshSection& Section)
    {
        return Section.Lod == 0 && Pieced.IsValidIndex(Section.Part + 1) && Pieced[Section.Part + 1] == 0;
    };
    const FColor Made = FColor::Lerp(Color, FColor::Black(), MadeDimming);
    int32 Count = 0;
    for (const FMeshSection& Section : Mesh.Sections)
    {
        Count += IsMade(Section) ? static_cast<int32>(Section.IndexCount / 3) : 0;
    }
    const int32 Step = FMath::Max(Count / MaxMeshTriangles, 1);
    for (const FMeshSection& Section : Mesh.Sections)
    {
        if (!IsMade(Section))
        {
            continue;
        }
        const FTransform Space =
            Section.Part >= 0 ? FMeshes::GetNodeTransform(Mesh, Mesh.Parts[Section.Part].Node) : FTransform();
        for (int32 Triangle = 0; Triangle < static_cast<int32>(Section.IndexCount / 3); Triangle += Step)
        {
            const int32 First = static_cast<int32>(Section.FirstIndex) + Triangle * 3;
            const FVector A = Where.TransformPosition(
                Space.TransformPosition(Mesh.Vertices[static_cast<int32>(Mesh.Indices[First])].Position));
            const FVector B = Where.TransformPosition(
                Space.TransformPosition(Mesh.Vertices[static_cast<int32>(Mesh.Indices[First + 1])].Position));
            const FVector C = Where.TransformPosition(
                Space.TransformPosition(Mesh.Vertices[static_cast<int32>(Mesh.Indices[First + 2])].Position));
            AddLine(Out, Made, A, B);
            AddLine(Out, Made, B, C);
            AddLine(Out, Made, C, A);
        }
    }
}

void FPhysics3DDebug::AddHeightField(const MPhysics3D* Physics, const FCollider3DComponent& Collider,
    const FTransform& Where, FColor Color, TArray<FDebugShape>& Out)
{
    // The field spans Size around the entity, with the image's rows toward +X and each row toward -Y
    const FGrayImage* const Map = Physics != nullptr ? Physics->FindHeightMap(Collider.HeightMap) : nullptr;
    const float Lowest = Collider.HeightRange.X;
    const float Highest = Collider.HeightRange.Y;
    if (Map == nullptr || Map->Height < 2 || Map->Width < 2 || Highest <= Lowest)
    {
        const FVector Size{Collider.Size.X, Collider.Size.Y, FMath::Max(Highest - Lowest, 0.0f)};
        AddBox(Out, Color,
            Where.Location + Where.Rotation.RotateVector(Collider.Offset + FVector::Up() * ((Lowest + Highest) * 0.5f)),
            Size, Where.Rotation);
        return;
    }
    const FVector2 Cell{
        Collider.Size.X / static_cast<float>(Map->Height - 1), Collider.Size.Y / static_cast<float>(Map->Width - 1)};
    const auto PointAt = [&Collider, &Where, Map, Cell](int32 Row, int32 Column)
    {
        const float Height = Map->GetHeight(Column, Row, Collider.HeightRange);
        return Where.Location
            + Where.Rotation.RotateVector(Collider.Offset
                + FVector{-Collider.Size.X * 0.5f + Cell.X * static_cast<float>(Row),
                    Collider.Size.Y * 0.5f - Cell.Y * static_cast<float>(Column), Height});
    };
    // A line leaves out the steps that start in a hole, judged by the cell after the step's first point
    const auto IsHole = [Map](int32 Row, int32 Column)
    {
        return Map->IsHole(FMath::Min(Column, Map->Width - 2), FMath::Min(Row, Map->Height - 2));
    };
    const int32 RowStep = FMath::Max((Map->Height - 1) / MaxFieldLines, 1);
    const int32 ColumnStep = FMath::Max((Map->Width - 1) / MaxFieldLines, 1);
    for (int32 Row = 0; Row < Map->Height; Row += RowStep)
    {
        for (int32 Column = 0; Column + ColumnStep < Map->Width; Column += ColumnStep)
        {
            if (!IsHole(Row, Column))
            {
                AddLine(Out, Color, PointAt(Row, Column), PointAt(Row, Column + ColumnStep));
            }
        }
    }
    for (int32 Column = 0; Column < Map->Width; Column += ColumnStep)
    {
        for (int32 Row = 0; Row + RowStep < Map->Height; Row += RowStep)
        {
            if (!IsHole(Row, Column))
            {
                AddLine(Out, Color, PointAt(Row, Column), PointAt(Row + RowStep, Column));
            }
        }
    }
}

void FPhysics3DDebug::DrawContact(MDebugDraw& Debug, const FContact3D& Contact)
{
    for (const FVector Axis : {FVector::Forward(), FVector::Right(), FVector::Up()})
    {
        Debug.Line3D(Contacts, Contact.Point - Axis * 6.0f, Contact.Point + Axis * 6.0f, ContactDrawTime);
    }
    Debug.Line3D(Contacts, Contact.Point, Contact.Point + Contact.Normal * 30.0f, ContactDrawTime);
}

void FPhysics3DDebug::DrawVelocity(MDebugDraw& Debug, const FVector& Location, const FVector& Velocity)
{
    Debug.Line3D(Velocities, Location, Location + Velocity * 0.25f);
}
