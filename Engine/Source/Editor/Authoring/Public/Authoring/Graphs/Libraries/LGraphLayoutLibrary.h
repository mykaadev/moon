#pragma once

#include "Core/CoreMinimal.h"
#include "World/Graphs/Types/GraphKindTypes.h"

// Where everything in the box of a node lies, in points at the zoom 1 from its top left corner
struct FGraphNodeLayout final
{
    /** The size of the box */
    FVector2 Size;

    /** The middle of each pin */
    TArray<FVector2> Pins;

    /** The top left corner of its picture, when it has one */
    FVector2 Picture;

    /** Where the field of each pin ends, from the left side of the box */
    TArray<float> FieldEnds;

    /** The top left corner of the summary, and the right end of its lines */
    FVector2 Lines;
    float LinesEnd = 0.0f;
};

// Places the title, the pins and the summary of a node in its box, the same way for every kind of graph
class LGraphLayoutLibrary final
{
public: // Variables
    /** The height of the title */
    static constexpr float TitleHeight = 26.0f;

    /** The height of a row of pins, and of one in which a value can be set */
    static constexpr float PinHeight = 18.0f;
    static constexpr float FieldHeight = 24.0f;

    /** The height of a line of the summary */
    static constexpr float LineHeight = 16.0f;

    /** The size of the picture of what a node gives */
    static constexpr float PictureSize = 72.0f;

    /** How far a pin lies inside the box, and how far its label starts behind its middle */
    static constexpr float PinInset = 14.0f;
    static constexpr float LabelGap = 11.0f;

    /** The space between the title and whom it is about */
    static constexpr float SubjectGap = 8.0f;

    /** The space at the sides of a field without a pin, and of the summary */
    static constexpr float Side = 10.0f;

    /** The space between a label and the field of its value */
    static constexpr float FieldGap = 6.0f;

public: // Functions
    LGraphLayoutLibrary() = delete;

    /** Where everything lies in the box of a node that shows Desc */
    [[nodiscard]] static FGraphNodeLayout Place(const FGraphNodeDesc& Desc);

    /** True when the box shows the name of the pin Index of Desc: only where a person needs it to tell pins apart */
    [[nodiscard]] static bool HasLabel(const FGraphNodeDesc& Desc, int32 Index);

    /** The text beside Pin when it has one: its own, that of a field without a pin, or its name */
    [[nodiscard]] static FStringView GetLabel(const FGraphPin& Pin) { return !Pin.Label.IsEmpty() ? Pin.Label.View() : (!Pin.bLinks && !Pin.Hint.IsEmpty() ? Pin.Hint.View() : Pin.Name.View()); }

    /** The least width of the field for a value of Property, which holds Text when it is a text */
    [[nodiscard]] static float GetFieldWidth(const FPropertyInfo& Property, FStringView Text);

private: // Functions
    /** About how wide Text is. The box is made without its font, and the view cuts what does not fit */
    [[nodiscard]] static float GuessWidth(FStringView Text);
};
