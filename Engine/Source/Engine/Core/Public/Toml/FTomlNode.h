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

    /** Constructor */
    FTomlNode() = default;

    /** Whether the node is there */
    [[nodiscard]] bool IsValid() const { return Node != nullptr; }

    /** Whether the node is a table of keys */
    [[nodiscard]] bool IsTable() const;

    /** Whether the node is an array */
    [[nodiscard]] bool IsArray() const;

    /** Whether the node is text in quotes */
    [[nodiscard]] bool IsString() const;

    /** Whether the node is a whole number */
    [[nodiscard]] bool IsInteger() const;

    /** Whether the node is a number with a fraction or an exponent */
    [[nodiscard]] bool IsFloat() const;

    /** Whether the node is true or false */
    [[nodiscard]] bool IsBool() const;

    /** The value under Key of a table, or an empty node */
    [[nodiscard]] FTomlNode operator[](FStringView Key) const;

    /** The item at Index of an array, or an empty node */
    [[nodiscard]] FTomlNode At(int32 Index) const;

    /** The node at a path of keys and indices such as "Asset.Import" or "Node[2].Name", or an empty node */
    [[nodiscard]] FTomlNode AtPath(FStringView Path) const;

    /** The number of items of an array or keys of a table; 0 for anything else */
    [[nodiscard]] int32 Num() const;

    /** The items of an array, in order; empty for anything else */
    [[nodiscard]] TArray<FTomlNode> GetItems() const;

    /** The keys of a table, sorted; empty for anything else */
    [[nodiscard]] TArray<FString> GetKeys() const;

    /** The value of a boolean */
    [[nodiscard]] TOptional<bool> GetBool() const;

    /** The value of a whole number */
    [[nodiscard]] TOptional<int64> GetInteger() const;

    /** The value of a number, whole or not */
    [[nodiscard]] TOptional<double> GetNumber() const;

    /** The text of a string */
    [[nodiscard]] TOptional<FString> GetString() const;

private:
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
