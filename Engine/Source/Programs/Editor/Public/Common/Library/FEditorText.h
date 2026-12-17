#pragma once

#include "CoreMinimal.h"

// Text the editor's tools show the same way, such as how long ago something happened
class FEditorText final
{
public: // Functions
    FEditorText() = delete;

    /** The middle dot with a space on each side that separates the parts of a line */
    static constexpr FStringView Separator = " \xC2\xB7 ";

    /** How long ago Time was, in seconds of the trace clock, such as "now", "4 min" or "2 h" */
    [[nodiscard]] static FString FormatAge(double Time);

    /**
     * What Mesh holds, in two lines: its triangles, draws, images, nodes and sockets; then its
     * collision shapes or how a body collides without them, and, when it has any, its levels of
     * detail with each one's triangles, its parts and how many warnings it has
     */
    [[nodiscard]] static TArray<FString> DescribeMesh(const struct FMeshData& Mesh);

    /** Each level of detail's triangles in Mesh, the full mesh first; parts left out */
    [[nodiscard]] static TArray<int32> CountLodTriangles(const struct FMeshData& Mesh);

    /** How many images Mesh's materials show, each once */
    [[nodiscard]] static int32 CountImages(const struct FMeshData& Mesh);

    /** A size in bytes the way a person reads it, such as "740 B", "84 KB" or "1.9 MB" */
    [[nodiscard]] static FString FormatBytes(uint64 Bytes);

    /** A length in centimeters the way a person reads it, such as "4.2 cm", "1.80 m" or "240 m" */
    [[nodiscard]] static FString FormatLength(float Centimeters);

    /** A size in centimeters, its length, width and height in the unit that fits the longest, such as "4.20 x 1.80 x 1.50 m" */
    [[nodiscard]] static FString FormatSize(const FVector& Centimeters);

    /** Text cut to 24 characters, with an ellipsis */
    [[nodiscard]] static FString Shorten(FStringView Text);
};
