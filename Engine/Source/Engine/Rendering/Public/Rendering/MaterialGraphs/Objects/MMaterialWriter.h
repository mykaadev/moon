#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/MaterialGraphs/Types/MaterialGraphTypes.h"

// Writes the shader of a material graph. Each node gets it to read its inputs and to give its outputs
class MMaterialWriter final
{
public: // Functions
    /** Writes the shader of Graph, from its Surface back to all that it needs */
    [[nodiscard]] static FMaterialCode Write(const struct FMaterialGraph& Graph);

    /** The mistake in the code of a node that the compiler's message Error is about; empty for one that no code of a person made */
    [[nodiscard]] static TOptional<struct FGraphProblem> ReadMistake(FStringView Error);

    /** Writes a surface that shows what each node of Graph with a picture gives. A node with a problem has none */
    [[nodiscard]] static struct FMaterialPreviews WritePreviews(const struct FMaterialGraph& Graph);

    /** True when a link ends at Input of the node */
    [[nodiscard]] bool IsLinked(FStringView Input) const;

    /** What the link that ends at Input gives; without one Value, which people change without a new shader */
    template <typename ValueType>
    [[nodiscard]] FMaterialTerm Read(FStringView Input, const ValueType& Value)
    {
        return IsLinked(Input) ? ReadLink(Input) : Keep(Value);
    }

    /** The same as the code of Width numbers. One number fills all of them; any other count is a problem of the node */
    template <typename ValueType>
    [[nodiscard]] FString ReadAs(int32 Width, FStringView Input, const ValueType& Value)
    {
        return Widen(Read(Input, Value), Width, Input);
    }

    /** What the link that ends at Input gives; without one, the code Else */
    [[nodiscard]] FMaterialTerm ReadOr(FStringView Input, const FMaterialTerm& Else);

    /** What the Set Value with the name Name keeps */
    [[nodiscard]] FMaterialTerm ReadNamed(FStringView Name);

    /** The value that the scene has under Name; Else in a scene without it */
    [[nodiscard]] FMaterialTerm ReadScene(FStringView Name, const FMaterialTerm& Else);

    /** Works out Code, which a person wrote, and gives its Width numbers. It knows each of Values by the name in Names at the same place */
    [[nodiscard]] FMaterialTerm Call(int32 Width, FStringView Code, const TArray<FString>& Names, const TArray<FMaterialTerm>& Values);

    /** Makes First and Second as wide as the wider one, and gives how wide that is */
    int32 Match(FMaterialTerm& First, FMaterialTerm& Second);

    /** The place on an image that Input gives, or that of the mesh's texture without a link, repeated Tiling times */
    [[nodiscard]] FMaterialPlace ReadPlace(FStringView Input, float Tiling);

    /** Keeps a value beside the material, and gives the code that reads it. With a Name materials can change it */
    [[nodiscard]] FMaterialTerm Keep(float Value, FStringView Name = "");
    [[nodiscard]] FMaterialTerm Keep(FVector2 Value);
    [[nodiscard]] FMaterialTerm Keep(const FVector& Value);
    [[nodiscard]] FMaterialTerm Keep(FColor Value, FStringView Name = "");

    /** Keeps the image Id, of which the code reads Read, and gives the code of its number, which ReadImage in MaterialGraph.slang takes */
    [[nodiscard]] FString KeepImage(FAssetId Id, EMaterialImage Read, FStringView Name = "");

    /** Works Code out once, and gives the name of its Width numbers */
    FMaterialTerm Set(int32 Width, FStringView Code);

    /** Says that the node gives Term at Output */
    void Give(FStringView Output, const FMaterialTerm& Term);

    /** For the Surface, before it reads anything else: writes how much of it is there as a function of its own, which runs while the
     * triangles are drawn. For glass that is what Input gives, or Value; anything else has holes only when a link ends at Input */
    void WriteCover(FStringView Input, float Value, bool bGlass);

    /** True when Output of the node cuts the holes of the surface as it is */
    [[nodiscard]] bool CutsHoles(FStringView Output) const;

    /** Says that what the node gives changes with the time or the eye, though the mesh stays where it is */
    void MarkMoving() { bMoving = true; }

    /** Says that what the node gives changes with the way that the surface faces, so that its picture shows a ball */
    void MarkFacing() { bFacing = true; }

    /** Says what is wrong with the node, in words for a person */
    void Fail(FStringView Message);

    /** The type of Width numbers, such as float3 */
    [[nodiscard]] static FString GetType(int32 Width);

private: // Types
    /** A function of the shader while it is written */
    struct FFunction final
    {
        /** Its lines */
        FString Body;

        /** What its nodes gave, by GetPin */
        TMap<FString, FMaterialTerm> Given;
    };

private: // Functions
    /** Writes the shader of InGraph */
    explicit MMaterialWriter(const struct FMaterialGraph& InGraph);

    /** Writes the whole shader */
    void WriteAll();

    /** Writes the function that gives the color of the picture of the node Node; false when it has none */
    [[nodiscard]] bool WritePreview(int32 Node, FStringView Name);

    /** What the link that ends at Input gives */
    [[nodiscard]] FMaterialTerm ReadLink(FStringView Input);

    /** What Output of the node Node gives, which Input of the node that is written now takes */
    [[nodiscard]] FMaterialTerm ReadOutput(int32 Node, FStringView Output, FStringView Input);

    /** The code that the shader starts with */
    [[nodiscard]] FStringView GetImports() const;

    /** The code of the entry points, which the engine runs */
    [[nodiscard]] FString GetEntries() const;

    /** Term as the code of Width numbers for Input */
    [[nodiscard]] FString Widen(const FMaterialTerm& Term, int32 Width, FStringView Input);

    /** Makes room for Value, once for each time that the node asks, whatever function it is written into */
    int32 KeepNumbers(TArrayView<const float> Value, FMaterialSlot Slot);

    /** The code that reads Width numbers from Place on */
    [[nodiscard]] static FString GetNumbers(int32 Place, int32 Width);

    /** The link that ends at Input of the node Node, or null */
    [[nodiscard]] const FGraphLink* FindLink(int32 Node, FStringView Input) const;

    /** What names a pin of a node of the graph */
    [[nodiscard]] static FString GetPin(FStringView Node, FStringView Pin);

private: // Variables
    /** The graph */
    const struct FMaterialGraph& Graph;

    /** What it becomes */
    FMaterialCode Made;

    /** The place of its Surface; IndexNone while pictures are written */
    int32 Surface = IndexNone;

    /** The functions that are written now: the last one gets the code */
    TArray<FFunction> Functions;

    /** The text of the finished ones, and the name of each, by the pin that it gives */
    FString Finished;
    TMap<FString, FString> Names;

    /** The nodes that wait for their inputs, by their places; the last one is written now */
    TArray<int32> Nodes;

    /** How many values the last one kept so far, and where each value of each node lies */
    int32 Kept = 0;
    TMap<FString, int32> Places;

    /** The nodes by their ids, and the links by the pins where they end */
    TMap<FString, int32> NodesById;
    TMap<FString, int32> LinksByEnd;

    /** The nodes that keep a value, by its name */
    TMap<FString, int32> NodesByName;

    /** Whether a node so far said that what it gives changes with the time or the eye */
    bool bMoving = false;

    /** The same for the way that the surface faces */
    bool bFacing = false;

    /** How many names it gave */
    int32 NameCount = 0;
};
