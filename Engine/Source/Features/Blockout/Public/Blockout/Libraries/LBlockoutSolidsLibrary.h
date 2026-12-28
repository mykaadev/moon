#pragma once

#include "Blockout/Types/BlockoutTypes.h"
#include "Blockout/Types/FBlockoutSolid.h"
#include "Core/CoreMinimal.h"

// Makes, measures and changes the solids of blockout meshes. What changes a solid keeps the numbers of its faces where it
// can, and adds new ones at the end
class LBlockoutSolidsLibrary final
{
public: // Functions
    LBlockoutSolidsLibrary() = delete;

    /** The outline Outline, whichever way it turns, pulled up from height 0 to Height */
    [[nodiscard]] static FBlockoutSolid MakePrism(const TArray<FVector2>& Outline, float Height);

    /** The way face Face faces, with a length of 1 */
    [[nodiscard]] static FVector GetNormal(const FBlockoutSolid& Solid, int32 Face);

    /** The way face Face of a solid that stands at Space faces in the world, also when Space stretches or mirrors it */
    [[nodiscard]] static FVector GetWorldNormal(const FBlockoutSolid& Solid, int32 Face, const FTransform& Space);

    /** The middle of the corners of face Face */
    [[nodiscard]] static FVector GetCenter(const FBlockoutSolid& Solid, int32 Face);

    /** The triangles that fill face Face, three points of the solid each, turning as front faces */
    [[nodiscard]] static TArray<int32> Fill(const FBlockoutSolid& Solid, int32 Face);

    /** Face and every face that carries it on without a bend, such as the two around a window */
    [[nodiscard]] static TArray<int32> GatherFlat(const FBlockoutSolid& Solid, int32 Face);

    /** A number that no face of Solid has as its Side, nor any above it */
    [[nodiscard]] static int32 GetFreeSide(const FBlockoutSolid& Solid);

    /** The sides of all faces, once each, without those inside one flat side of the mesh */
    [[nodiscard]] static TArray<FBlockoutEdge> GatherEdges(const FBlockoutSolid& Solid);

    /** True when Edge is one that GatherEdges gives, found without gathering them */
    [[nodiscard]] static bool HasEdge(const FBlockoutSolid& Solid, const FBlockoutEdge& Edge);

    /** The points of the faces Faces, once each */
    [[nodiscard]] static TArray<int32> GatherPoints(const FBlockoutSolid& Solid, const TArray<int32>& Faces);

    /** The box around the points; both 0 without any */
    static void GetBounds(const FBlockoutSolid& Solid, FVector& OutMin, FVector& OutMax);

    /** The first face that the line from Start along Direction meets from its front */
    [[nodiscard]] static TOptional<FBlockoutHit> Raycast(
        const FBlockoutSolid& Solid, const FVector& Start, const FVector& Direction);

    /** Solid with every point taken from the space of Space to that around it */
    [[nodiscard]] static FBlockoutSolid Transform(const FBlockoutSolid& Solid, const FTransform& Space);

    /** Solid seen from the space of Space, which it is around */
    [[nodiscard]] static FBlockoutSolid InverseTransform(const FBlockoutSolid& Solid, const FTransform& Space);

    /** Moves the points Points by Offset. A face that would bend becomes triangles */
    static void MovePoints(FBlockoutSolid& Solid, const TArray<int32>& Points, const FVector& Offset);

    /** Pulls the faces Faces away together by Offset, with new faces along their sides */
    static void ExtrudeFaces(FBlockoutSolid& Solid, const TArray<int32>& Faces, const FVector& Offset);

    /** Puts a frame of new faces, Width wide, inside the outline of the flat faces Faces, which shrink. False, with
     * nothing changed, when they are too small for it */
    static bool InsetFaces(FBlockoutSolid& Solid, const TArray<int32>& Faces, float Width);

    /** Takes the faces Faces away, which leaves a hole */
    static void DeleteFaces(FBlockoutSolid& Solid, const TArray<int32>& Faces);

    /** Turns every face around, such as to make a room of a box */
    static void TurnInsideOut(FBlockoutSolid& Solid);

    /** Cuts every face in two along the plane through Point that faces Normal, so each side can move on its own */
    static void Slice(FBlockoutSolid& Solid, const FVector& Point, const FVector& Normal);

    /** The lines along which Slice would cut, two places each */
    [[nodiscard]] static TArray<FVector> GetSection(const FBlockoutSolid& Solid, const FVector& Point, const FVector& Normal);

    /** What is left when Second works on First as How says; both must be closed */
    [[nodiscard]] static FBlockoutSolid Combine(
        const FBlockoutSolid& First, const FBlockoutSolid& Second, EBlockoutCombine How);

    /** True when every side belongs to two faces, one each way, so there is an inside */
    [[nodiscard]] static bool IsClosed(const FBlockoutSolid& Solid);

    /** The corners of face Face on a flat plane, which turn from X to Y. OutX and OutY are its directions */
    [[nodiscard]] static TArray<FVector2> Lay(const FBlockoutSolid& Solid, int32 Face, FVector& OutX, FVector& OutY);

private: // Types
    /** A side of an outline, from a point to the next */
    struct FOutlineSide final
    {
        int32 From = 0;
        int32 To = 0;
    };

private: // Functions
    /** Cuts the faces that are not flat into triangles */
    static void Flatten(FBlockoutSolid& Solid);

    /** Leaves out the points that no face uses */
    static void DropPoints(FBlockoutSolid& Solid);

    /** Gives the faces Faces points of their own, joined to the old ones by faces along their outline. OutPoints get
     * the new points and OutEdges the outline, both by their old numbers */
    static void Detach(FBlockoutSolid& Solid, const TArray<int32>& Faces, TMap<int32, int32>& OutPoints,
        TArray<FOutlineSide>& OutEdges);
};
