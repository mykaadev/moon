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

    /** Text cut to 24 characters, with an ellipsis */
    [[nodiscard]] static FString Shorten(FStringView Text);
};
