#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Style/Types/FUIIcon.h"

// When a node shows one of its pins or fields. One that a link uses always shows
enum class EGraphShow : uint8
{
    Always,
    WhenSet,  // While its value is not the one that it starts with
    WhenOpen, // Only in a node that a person opened with a double click
};

// A place on a node where links start or end
struct FGraphPin final
{
    /** The name that links in files hold, such as "Then" */
    FString Name;

    /** The text beside it; the name when empty */
    FString Label;

    /** What passes through it: links join pins of one type */
    FName Type;

    /** True on the left side, where links end; false on the right side, where they start */
    bool bInput = false;

    /** True when it takes many links; a new link to one that does not takes the place of the old one */
    bool bMany = false;

    /** True for the pins that say what runs next; false for those that a value passes through */
    bool bRuns = false;

    /** False for a value that people only set on the node: it has a field and no pin, so nothing links to it */
    bool bLinks = true;

    /** Its color and that of the links that start at it; not set for the color of its type */
    TOptional<EUIHue> Hue;

    /** When it shows. A node is quick to read when it only shows what matters most, as the details have everything */
    EGraphShow Show = EGraphShow::Always;

    /** The name of a property whose field stands in place of the label, such as how a number compares */
    FString Before;

    /** The property with the value of an input while no link ends at it, or null. The tools set it, by the name of the input */
    const struct FPropertyInfo* Property = nullptr;

    /** The property that Before names, or null. The tools set it */
    const struct FPropertyInfo* BeforeProperty = nullptr;

    /** Where both properties are from the value of the node, such as "Action." for those of the action that a step does; empty for its own. The tools set it */
    FString Within;

    /** What its field shows while it is empty: the name of its property. The tools set it */
    FString Hint;

    /** The value of a text, which makes the node as wide as it needs. The tools set it */
    FString Text;
};

// What a node shows, and its pins
struct FGraphNodeDesc final
{
public: // Functions
    /** Adds a pin that runs the node. Many links can end at it */
    void AddExecute(FStringView Name = "Execute") { AddPin(Name, "Execute", true, true).bRuns = true; }

    /** Adds a pin that runs the next node, once this one is done or something happened. One link starts at it */
    void AddExit(FStringView Name = "Exit") { AddPin(Name, "Execute", false, false).bRuns = true; }

    /** Adds a value that the node takes, from one link unless bMany is true. An input with the name of a property that a person
     * can change has that value while no link ends at it, and without a Type it gets that of the property */
    FGraphPin& AddInput(FStringView Name, FName Type = FName(), bool bMany = false) { return AddPin(Name, Type, true, bMany); }

    /** Adds a value that the node gives, to many links unless bMany is false */
    FGraphPin& AddOutput(FStringView Name, FName Type = FName(), bool bMany = true) { return AddPin(Name, Type, false, bMany); }

    /** Adds the field of the property Name, without a pin: for a value that no link gives, such as how two numbers compare */
    FGraphPin& AddField(FStringView Name)
    {
        FGraphPin& Pin = AddPin(Name, FName(), true, false);
        Pin.bLinks = false;
        return Pin;
    }

    /** True when links start or end at it; false for a node that arrows join at its border */
    [[nodiscard]] bool HasPins() const
    {
        return Pins.ContainsByPredicate([](const FGraphPin& Pin)
        {
            return Pin.bLinks;
        });
    }

    /** The pin on the side bInput with the name Name, or null */
    [[nodiscard]] const FGraphPin* FindPin(FStringView Name, bool bInput) const
    {
        return Pins.FindByPredicate([Name, bInput](const FGraphPin& Pin)
        {
            return Pin.bLinks && Pin.bInput == bInput && Pin.Name == Name;
        });
    }

public: // Variables
    /** The text on it */
    FString Title;

    /** Whom or what it is about, fainter behind the title, such as the name of an entity; empty for none */
    FString Subject;

    /** A line or more about its values, below the title; empty for none */
    FString Summary;

    /** True for a node that others lie in, such as a state machine: a double click opens it */
    bool bOpens = false;

    /** Its icon; that of the kind when None */
    FUIIcon Icon = EUIIcon::None;

    /** The color of its icon */
    EUIHue Hue = EUIHue::Gray;

    /** Where its links start and end, and its fields, in the order from the top. A node without pins is joined by arrows at its border */
    TArray<FGraphPin> Pins;

    /** True to keep room below its pins for a small picture of what it gives, which a pane of the window fills in */
    bool bPicture = false;

    /** What is wrong with its values, in words for a person */
    TArray<FString> Problems;

private: // Functions
    /** Adds a pin */
    FGraphPin& AddPin(FStringView Name, FName Type, bool bInput, bool bMany)
    {
        FGraphPin& Pin = Pins.Emplace();
        Pin.Name = FString(Name);
        Pin.Type = Type;
        Pin.bInput = bInput;
        Pin.bMany = bMany;
        return Pin;
    }
};

// What an arrow between two nodes without pins shows
struct FGraphLinkDesc final
{
    /** The text on it, such as when it is taken; empty for none */
    FString Label;
};

// The nodes that lie in a new node from the start, for one that opens
struct FGraphStart final
{
public: // Types
    /** A node */
    struct FNode final
    {
        /** What it holds, one of the types of the kind */
        const struct FStructInfo* Type = nullptr;

        /** The place of its top left corner */
        FVector2 Place;
    };

    /** A link between two of the nodes, by their places in Nodes */
    struct FLink final
    {
        int32 From = 0;
        FString Out;
        int32 To = 0;
        FString In;
    };

public: // Functions
    /** Adds a node that holds a ValueType at Place, and gives its place in Nodes */
    template <typename ValueType>
    int32 Add(FVector2 Place)
    {
        FNode& Node = Nodes.Emplace();
        Node.Type = &LReflectionLibrary::GetStruct<ValueType>();
        Node.Place = Place;
        return Nodes.Num() - 1;
    }

    /** Links the pin Out of the node From to the pin In of the node To */
    void Link(int32 From, FStringView Out, int32 To, FStringView In)
    {
        FLink& Added = Links.Emplace();
        Added.From = From;
        Added.Out = FString(Out);
        Added.To = To;
        Added.In = FString(In);
    }

public: // Variables
    /** The nodes */
    TArray<FNode> Nodes;

    /** The links between them */
    TArray<FLink> Links;
};

// What a node of a graph holds: derive the base struct of your own kind of nodes from it, marked with MSTRUCT(Kind)
struct FGraphValue
{
    FGraphValue() = default;
    FGraphValue(const FGraphValue&) = default;
    FGraphValue& operator=(const FGraphValue&) = default;
    virtual ~FGraphValue() = default;

    /** Adds the pins to Out and changes what it shows, which is the type's name at first */
    virtual void Describe([[maybe_unused]] FGraphNodeDesc& Out) const {}

    /** Adds to Out what lies in a new node of this type. Nothing for one that does not open */
    virtual void Begin([[maybe_unused]] FGraphStart& Out) const {}
};

// What a node that runs holds, such as a step of a quest: it has the pins Execute and Exit. Derive from it in place of FGraphValue
struct FGraphStep : public FGraphValue
{
    /** Adds Execute and Exit. Call it first from yours, then add the values that the node takes and gives */
    void Describe(FGraphNodeDesc& Out) const override
    {
        Out.AddExecute();
        Out.AddExit();
    }
};

// A node of a graph in a file. Derive your node from it and give it a TAnyOf called Value
struct FGraphNode
{
    /** What names it in the graph */
    MPROPERTY(AutoId)
    FString Id;

    /** The place of its top left corner in the editor */
    MPROPERTY()
    FVector2 Place;

    /** A person's note, shown below it */
    MPROPERTY(EditAnywhere)
    FString Note;

    /** The id of the group or of the node that it lies in; empty for the top of the graph */
    MPROPERTY()
    FString Inside;
};

// A link of a graph in a file. Derive from it for links with values of their own, and give it the function
// void Describe(FGraphLinkDesc& Out) const for a text on its arrows
struct FGraphLink
{
    /** What names it in the graph */
    MPROPERTY(AutoId)
    FString Id;

    /** The id of the node where it starts, and the name of the pin there; without a name for an arrow */
    MPROPERTY()
    FString From;

    MPROPERTY()
    FString Out;

    /** The id of the node where it ends, and the name of the pin there; without a name for an arrow */
    MPROPERTY()
    FString To;

    MPROPERTY()
    FString In;

    /** The points it passes in the editor */
    MPROPERTY()
    TArray<FVector2> Bends;
};

// A titled box behind the nodes of a graph; moving it moves what lies in it
struct MSTRUCT(DisplayName("Comment")) FGraphComment final
{
    /** What names it in the graph */
    MPROPERTY(AutoId)
    FString Id;

    MPROPERTY(EditAnywhere)
    FString Text;

    MPROPERTY(EditAnywhere)
    EUIHue Hue = EUIHue::Gray;

    /** The place of its top left corner, and its size */
    MPROPERTY()
    FVector2 Place;

    MPROPERTY(EditAnywhere)
    FVector2 Size;

    /** The id of the group or of the node that it lies in; empty for the top of the graph */
    MPROPERTY()
    FString Inside;
};

// A box that stands for the nodes that lie in it. It changes nothing when the graph runs
struct MSTRUCT(DisplayName("Group")) FGraphGroup final
{
    /** What names it in the graph */
    MPROPERTY(AutoId)
    FString Id;

    MPROPERTY(EditAnywhere)
    FString Text;

    /** The place of its top left corner */
    MPROPERTY()
    FVector2 Place;

    /** The id of the group or of the node that it lies in; empty for the top of the graph */
    MPROPERTY()
    FString Inside;
};

// Something wrong in a graph
struct FGraphProblem final
{
    /** Constructor */
    FGraphProblem(FString InPart, FString InMessage)
        : Part(MoveTemp(InPart)), Message(MoveTemp(InMessage))
    {
    }

    /** The id of the node or the link; empty for the whole graph */
    FString Part;

    /** What is wrong, in words for a person */
    FString Message;
};
