#pragma once

#include "Core/CoreMinimal.h"

// One value of a parsed TOML document; a missing node is empty and so is every lookup on it
class FTomlNode final
{
public: // Functions
    /** Parses Text; an error reads "SourceName:Line: what is wrong." */
    [[nodiscard]] static TResult<FTomlNode> Parse(FStringView Text, FStringView SourceName = {});

    /** Reads the file at Path and parses it, with Path in the errors */
    [[nodiscard]] static TResult<FTomlNode> ReadFile(FStringView Path);

    /** Parses Text as one value, such as 1.5, "Name" or [1, 2]; empty when it is not exactly one */
    [[nodiscard]] static FTomlNode ParseValue(FStringView Text);

    /** The lines of comment that Text starts with, so a file written again keeps them */
    [[nodiscard]] static FString ReadComment(FStringView Text);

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

    /** The node at a path of keys and indices such as "Node[2].Name" */
    [[nodiscard]] FTomlNode AtPath(FStringView Path) const;

    /** The items of an array, in order; empty for anything else */
    [[nodiscard]] TArray<FTomlNode> GetItems() const;

    /** The strings of an array, in order, skipping items that are not strings; empty for anything else */
    [[nodiscard]] TArray<FString> GetStrings() const;

    /** The numbers of an array, whole or not, in order, skipping other items; empty for anything else */
    [[nodiscard]] TArray<double> GetNumbers() const;

    /** The keys of a table, sorted; empty for anything else */
    [[nodiscard]] TArray<FString> GetKeys() const;

    /** The keys of a table, in the order of the text; empty for anything else */
    [[nodiscard]] TArray<FString> GetKeysInOrder() const;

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

    /** The value as TOML on one line, such as 1.5 or { Name = "Ship" }, with the keys of tables sorted */
    [[nodiscard]] FString ToText() const;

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
