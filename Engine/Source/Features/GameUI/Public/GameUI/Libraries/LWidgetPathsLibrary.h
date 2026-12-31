#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/FWidgetPath.h"
#include "GameUI/Types/FWidgetTree.h"

class MComponentRegistry;
class MWorld;
struct FPropertyInfo;

// Fills the names of widgets that are properties of components, so a HUD needs no code for them
class LWidgetPathsLibrary final
{
public: // Functions
    LWidgetPathsLibrary() = delete;

    /** The names that the widgets of Tree give, each once */
    [[nodiscard]] static TArray<FWidgetBindingName> GetNames(const FWidgetTree& Tree);

    /** The path that Binding names; unset when it names no component, an error when it does not fit */
    [[nodiscard]] static TResult<TOptional<FWidgetPath>> Parse(const FWidgetBindingName& Binding, const MComponentRegistry& Types);

    /** Adds what each of Paths reads in World to Bindings; words marked Localized go to its LocalizedTexts. An item of a list has a value for each property of
     * its struct, or Value for a list of plain values */
    static void AddValues(TArray<FWidgetPath>& Paths, MWorld& World, FWidgetBindings& Bindings);

private:
    /** Adds Name once to Names */
    static void AddName(TArray<FWidgetBindingName>& Names, FStringView Name, EWidgetBinding Type);

    /** The property that Text names, such as Health.Current; without a type when it names no component */
    [[nodiscard]] static TResult<FWidgetSource> ParseSource(FStringView Text, const MComponentRegistry& Types);

    /** Checks that a property of the type of Source can stand for Type */
    [[nodiscard]] static TResult<void> CheckType(const FWidgetSource& Source, EWidgetBinding Type, FStringView Name);

    /** Adds Value of Property as the text Name to Bindings, as one to translate when Property is marked Localized */
    static void AddText(FStringView Name, const FPropertyInfo& Property, const void* Value, FWidgetBindings& Bindings);

    /** Adds the items of the list that Property is, at Value, as the list Name */
    static void AddList(FStringView Name, const FPropertyInfo& Property, const void* Value, FWidgetBindings& Bindings);

    /** Adds Value of Property under Name to Bindings as all that it can stand for: a number as a text and a number, a struct as each of its properties */
    static void AddAll(FStringView Name, const FPropertyInfo& Property, const void* Value, FWidgetBindings& Bindings);

    /** The property's value in World, from the first entity that has the component; null for none */
    [[nodiscard]] static const void* FindValue(FWidgetSource& Source, MWorld& World);

    /** The text of Value of the type Type; a number without its fraction */
    [[nodiscard]] static FString ReadText(EPropertyType Type, const void* Value);
};
