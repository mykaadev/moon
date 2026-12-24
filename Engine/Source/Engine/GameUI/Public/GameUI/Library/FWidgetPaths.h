#pragma once

#include "CoreMinimal.h"
#include "GameUI/Data/FWidgetPath.h"
#include "GameUI/Data/FWidgetTree.h"

class MComponentRegistry;
class MWorld;

// Fills the names of widgets that are properties of components, so a HUD needs no code for them
class FWidgetPaths final
{
public: // Functions
    FWidgetPaths() = delete;

    /** The names that the widgets of Tree give, each once */
    [[nodiscard]] static TArray<FWidgetBindingName> GetNames(const FWidgetTree& Tree);

    /** The path that Binding names; unset when it names no component, an error when it does not fit */
    [[nodiscard]] static TResult<TOptional<FWidgetPath>> Parse(const FWidgetBindingName& Binding, const MComponentRegistry& Types);

    /** Adds what each of Paths reads in World to Bindings, except what Bindings has already; words marked Localized go to its LocalizedTexts */
    static void AddValues(TArray<FWidgetPath>& Paths, MWorld& World, FWidgetBindings& Bindings);

private:
    /** Adds Name once to Names */
    static void AddName(TArray<FWidgetBindingName>& Names, FStringView Name, EWidgetBinding Type);

    /** The property that Text names, such as Health.Current; without a type when it names no component */
    [[nodiscard]] static TResult<FWidgetSource> ParseSource(FStringView Text, const MComponentRegistry& Types);

    /** Checks that a property of the type of Source can stand for Type */
    [[nodiscard]] static TResult<void> CheckType(const FWidgetSource& Source, EWidgetBinding Type, FStringView Name);

    /** Adds the text that Path reads at Value to Bindings, as one to translate when its property is marked Localized */
    static void AddText(const FWidgetPath& Path, const void* Value, FWidgetBindings& Bindings);

    /** The property's value in World, from the first entity that has the component; null for none */
    [[nodiscard]] static const void* FindValue(FWidgetSource& Source, MWorld& World);

    /** The number that Source holds at Value */
    [[nodiscard]] static float ReadNumber(const FWidgetSource& Source, const void* Value);

    /** The text of what Source holds at Value; a number without its fraction */
    [[nodiscard]] static FString ReadText(const FWidgetSource& Source, const void* Value);
};
