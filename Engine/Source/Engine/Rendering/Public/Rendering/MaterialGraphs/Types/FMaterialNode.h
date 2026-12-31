#pragma once

#include "Core/Reflection/Types/TAnyOf.h"
#include "World/Graphs/Types/GraphKindTypes.h"

// A node of a material graph. Each struct that derives from it is one more type of node to pick, also one of a project
struct MSTRUCT(Kind, DisplayName("Material Node")) FMaterialNode : public FGraphValue
{
public: // Functions
    /** Writes the shader code of its outputs. It runs only when something needs one of them */
    virtual void Write([[maybe_unused]] class MMaterialWriter& Writer) const {}

    /** Adds the pin of something that the node works out. The first one shows as a small picture on the node */
    static FGraphPin& AddResult(FGraphNodeDesc& Out, FStringView Name, FName Type)
    {
        Out.bPicture = true;
        return Out.AddOutput(Name, Type);
    }

public: // Variables
    /** The types of its pins: a number, two or three of them, a color, how many it takes to fit, and how a normal leans */
    static constexpr FName Number = FName("Float");
    static constexpr FName Two = FName("Vector2");
    static constexpr FName Three = FName("Vector");
    static constexpr FName Color = FName("Color");
    static constexpr FName Any = FName("Numbers");
    static constexpr FName Normal = FName("Normal");
};
