#pragma once

#include "Blockout/Types/BlockoutTypes.h"
#include "Blockout/Types/FBlockoutSolid.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FDoubleVector.h"

// Cuts the faces of solids into pieces, and joins what is left of each face again
class LBlockoutPiecesLibrary final
{
public: // Functions
    LBlockoutPiecesLibrary() = delete;

    /** What is left when Second works on First as How says */
    [[nodiscard]] static FBlockoutSolid Combine(
        const FBlockoutSolid& First, const FBlockoutSolid& Second, EBlockoutCombine How);

    /** Solid with every face cut in two along the plane through Point that faces Normal */
    [[nodiscard]] static FBlockoutSolid Slice(const FBlockoutSolid& Solid, const FVector& Point, const FVector& Normal);

private: // Types
    /** A plane: the places whose distance along Normal is Offset */
    struct FPiecePlane final
    {
        FDoubleVector Normal;
        double Offset = 0.0;
    };

    /** A piece of a face that bends inward nowhere */
    struct FPiece final
    {
        /** Its corners in order */
        TArray<FDoubleVector> Corners;

        /** The plane of the face it comes from, which cutting never changes */
        FPiecePlane Plane;

        /** The face it comes from, its number the same for all pieces that may be joined again */
        int32 Source = 0;
        FAssetId Material;
        int32 Side = 0;
    };

    /** A place in a tree of planes that tell the inside of a solid from its outside */
    struct FNode final
    {
        FPiecePlane Plane;

        /** The places for what is before and behind the plane; IndexNone where all is outside, or inside */
        int32 Front = IndexNone;
        int32 Back = IndexNone;
    };

private: // Functions
    /** The faces of Solid as pieces, the first numbered FirstSource */
    [[nodiscard]] static TArray<FPiece> MakePieces(const FBlockoutSolid& Solid, int32 FirstSource);

    /** The plane through the middle of Corners that lies along them; without a normal when they are on one line */
    [[nodiscard]] static FPiecePlane GetPlane(const TArray<FDoubleVector>& Corners);

    /** Turns every piece around */
    static void Invert(TArray<FPiece>& Pieces);

    /** Cuts Piece along Plane into what is before and behind it. A piece in the plane goes before it when it faces the
     * same way, and else behind it; OutInPlane says so */
    static void Split(const FPiece& Piece, const FPiecePlane& Plane, TArray<FPiece>& OutFront, TArray<FPiece>& OutBack,
        bool& bOutInPlane);

    /** The tree of planes of Pieces, its root first */
    [[nodiscard]] static TArray<FNode> MakeTree(const TArray<FPiece>& Pieces);

    /** What of Pieces is outside the solid of Tree */
    [[nodiscard]] static TArray<FPiece> Clip(const TArray<FNode>& Tree, const TArray<FPiece>& Pieces);

    /** The pieces around the room of both solids */
    [[nodiscard]] static TArray<FPiece> Unite(const TArray<FPiece>& First, const TArray<FPiece>& Second);

    /** Pieces as a solid, with those of the same source joined where they make one face */
    [[nodiscard]] static FBlockoutSolid Join(const TArray<FPiece>& Pieces);

    /** Puts the points that lie on a side into it, so that faces beside each other share all points */
    static void ShareSides(FBlockoutSolid& Solid);

    /** Joins First and Second into one outline where they share a side; false when they do not make one */
    [[nodiscard]] static bool JoinOutlines(TArray<int32>& First, const TArray<int32>& Second);

    /** Leaves out the points in the middle of a straight side */
    static void DropStraight(FBlockoutSolid& Solid);
};
