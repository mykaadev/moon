#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Style/Types/FUIIcon.h"

// A place on a box where lines start or end, as it is drawn
struct FGraphPinView final
{
    /** The id of the node that has it: for a group, that of a node in it */
    FString Node;

    /** Its name in links */
    FString Name;

    /** The text beside it; empty when the box says enough without it */
    FString Label;

    /** What passes through it, and the color of that */
    FString Type;
    EUIHue Hue = EUIHue::Gray;

    /** True on the left side, where lines end */
    bool bInput = false;

    /** True when it takes many links */
    bool bMany = false;

    /** True for a pin that says what runs next, which is an arrow; one for a value is a circle */
    bool bRuns = false;

    /** False for a field without a pin */
    bool bLinks = true;

    /** For an input with a value while no link ends at it: the name of the property of the node, and the width of its field */
    FString Field;
    float FieldWidth = 0.0f;

    /** True for a field that takes all the space beside it, such as that of a text; others are as wide as their value needs */
    bool bFills = false;

    /** What the field shows while it is empty */
    FString Hint;

    /** Where the field ends, from the left side of the box */
    float FieldEnd = 0.0f;

    /** The name of the property whose field stands in place of the label, and its width; empty for none */
    FString Before;
    float BeforeWidth = 0.0f;

    /** True when a link of the graph uses it, also one that leaves the level that shows */
    bool bLinked = false;

    /** Its middle from the top left corner of the box, in points at the zoom 1 */
    FVector2 Offset;
};

// One box of a graph, as it is drawn
struct FGraphNodeView final
{
    /** The size of a box with a title and a detail */
    static constexpr FVector2 PlainSize = FVector2(176.0f, 36.0f);

    /** What names it, the same each time the graph is made, such as an id */
    FString Id;

    /** The text on it */
    FString Title;

    /** Whom or what it is about, fainter behind the title */
    FString Subject;

    /** The faint text below the title, such as its type */
    FString Detail;

    /** What its tooltip says */
    FString Tooltip;

    /** Its icon and the color of that */
    FUIIcon Icon = EUIIcon::None;
    EUIHue Hue = EUIHue::Gray;

    /** The asset it stands for; not valid for none. Its menu then has what an asset can do */
    FAssetId Asset;

    /** The place of its middle and its size, in points at the zoom 1 */
    FVector2 Place;
    FVector2 Size = PlainSize;

    /** Where lines start and end. Without one, they start in the middle of the right side and end in that of the left one */
    TArray<FGraphPinView> Pins;

    /** The lines of text about its values, the top left corner of the first one, and the right end of all */
    TArray<FString> Lines;
    FVector2 LinesPlace;
    float LinesEnd = 0.0f;

    /** The top left corner of the picture of what it gives, from that of the box; not set for none */
    TOptional<FVector2> PicturePlace;

    /** The texture that the picture is a part of, 0 while there is none, and the corners of that part from 0 to 1 */
    uint64 PictureTexture = 0;
    FVector2 PictureMin;
    FVector2 PictureMax = FVector2(1.0f, 1.0f);

    /** What is wrong with it, shown below the box in red; empty for nothing, and for a box that says it in another way */
    FString Problem;

    /** A person's note, shown below the box */
    FString Note;

    /** True for a group, which a person made around other boxes */
    bool bGroup = false;

    /** True when it opens to show what lies in it */
    bool bOpens = false;

    /** True when a double click shows the rest of its pins and fields, or hides them again */
    bool bUnfolds = false;
    bool bUnfolded = false;

    /** In a graph of columns: 0 for the middle column, less for the left, more for the right */
    int32 Column = 0;

    /** In a graph of columns: its place in the column, from the top */
    int32 Row = 0;

    /** True for the box that the graph is about */
    bool bMain = false;

    /** True when something is wrong with it, such as an asset that is gone */
    bool bBroken = false;

    /** True for a box without pins that arrows join at its edge */
    bool bArrows = false;

    /** True while it runs in a game that plays, and how far it is, from 0 to 1; not set for no end */
    bool bLit = false;
    TOptional<float> Progress;
};

// One line of a graph, from the right side of a box to the left side of another one
struct FGraphLinkView final
{
    /** Constructor */
    FGraphLinkView(int32 InFrom, int32 InTo)
        : From(InFrom), To(InTo)
    {
    }

    /** The indices of the boxes */
    int32 From = 0;
    int32 To = 0;

    /** The indices of the pins in the boxes, or IndexNone for the middle of a side */
    int32 Out = IndexNone;
    int32 In = IndexNone;

    /** What names it in a graph that people change, or empty */
    FString Id;

    /** The points that it passes */
    TArray<FVector2> Bends;

    /** True for a line that matters more than the others */
    bool bStrong = false;

    /** True when something is wrong with it, such as a pin that is gone */
    bool bBroken = false;

    /** What is wrong with it, for a person to read; an arrow shows it below its text */
    FString Problem;

    /** True for a straight arrow from the edge of a box to that of another one, with the text on it */
    bool bArrow = false;
    FString Label;

    /** The size of the box around the text, in points at the zoom 1. What draws the graph sets it, as it knows the font */
    FVector2 LabelSize;

    /** True while something passes it in a game that plays */
    bool bLit = false;

    [[nodiscard]] bool operator==(const FGraphLinkView& Other) const = default;
};

// A titled box behind the boxes of a graph, as it is drawn
struct FGraphCommentView final
{
    /** What names it in the graph */
    FString Id;

    /** The text at its top */
    FString Text;

    /** Its color */
    EUIHue Hue = EUIHue::Gray;

    /** The place of its top left corner and its size, in points at the zoom 1 */
    FVector2 Place;
    FVector2 Size;
};
