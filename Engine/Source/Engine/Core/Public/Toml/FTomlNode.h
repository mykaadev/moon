#pragma once

#include "CoreMinimal.h"

// One value of a parsed TOML document: a table, an array or a single value. A node that is not
// there (a missing key, an index past the end, a value of another type) is empty, and every lookup
// on an empty node is empty too, so a path reads in one line. Each node keeps its document alive
//
//     const TResult<FTomlNode> Root = FTomlNode::ReadFile(Path);
//     const FString Name = (*Root)["Project"]["Name"].GetString().Get("Untitled");
//     for (const FTomlNode& Item : (*Root)["Node"].GetItems()) { ... }
class FTomlNode final
{
public: // Functions
    /** Parses Text; an error reads "SourceName:Line: what is wrong.", or "line Line: ..." without a SourceName */
    [[nodiscard]] static TResult<FTomlNode> Parse(FStringView Text, FStringView SourceName = {});

    /** Reads the file at Path and parses it, with Path in the errors */
    [[nodiscard]] static TResult<FTomlNode> ReadFile(FStringView Path);

    /** Parses Text as one value, such as 1.5, "Name" or [1, 2]; empty when it is not exactly one */
    [[nodiscard]] static FTomlNode ParseValue(FStringView Text);

    /** Constructor */
    FTomlNode() = default;

    /** Whether the node is there */
    [[nodiscard]] bool IsValid() const { return Node != nullptr; }

    /** Whether the node is a table of keys */
    [[nodiscard]] bool IsTable() const;

    /** Whether the node is an array */
    [[nodiscard]] bool IsArray() const;

    /** The value under Key of a table, or an empty node */
    [[nodiscard]] FTomlNode operator[](FStringView Key) const;

    /** The node at a path of keys and indices such as "Asset.Import" or "Node[2].Name", or an empty node */
    [[nodiscard]] FTomlNode AtPath(FStringView Path) const;

    /** The items of an array, in order; empty for anything else */
    [[nodiscard]] TArray<FTomlNode> GetItems() const;

    /** The strings of an array, in order, skipping items that are not strings; empty for anything else */
    [[nodiscard]] TArray<FString> GetStrings() const;

    /** The numbers of an array, whole or not, in order, skipping other items; empty for anything else */
    [[nodiscard]] TArray<double> GetNumbers() const;

    /** The keys of a table, sorted; empty for anything else */
    [[nodiscard]] TArray<FString> GetKeys() const;

    /** The value of a boolean */
    [[nodiscard]] TOptional<bool> GetBool() const;

    /** The value of a whole number */
    [[nodiscard]] TOptional<int64> GetInteger() const;

    /** The value of a whole number that fits in an int32 */
    [[nodiscard]] TOptional<int32> GetInt32() const;

    /** The value of a number, whole or not */
    [[nodiscard]] TOptional<double> GetNumber() const;

    /** The value of a number as the float nearest to its text, rounded once */
    [[nodiscard]] TOptional<float> GetFloat() const;

    /** The text of a string */
    [[nodiscard]] TOptional<FString> GetString() const;

private: // Functions
    /** Constructor */
    FTomlNode(const TSharedPtr<const struct FTomlDocument>& InDocument, const void* InNode);

    /** A node of the same document, or an empty node when InNode is null */
    [[nodiscard]] FTomlNode Child(const void* InNode) const;

private: // Variables
    /** The parsed document the node belongs to, kept alive by every node of it */
    TSharedPtr<const struct FTomlDocument> Document;

    /** The node inside Document, or null for an empty node */
    const void* Node = nullptr;
};
