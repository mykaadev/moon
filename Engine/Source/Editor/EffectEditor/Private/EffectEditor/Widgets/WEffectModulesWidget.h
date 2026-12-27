#pragma once

#include "Core/Style/Types/FUIIcon.h"
#include "EffectEditor/Types/FEffectEditorData.h"

// The column with what the chosen emitter does: its modules in their groups, and its look
class WEffectModulesWidget final
{
public: // Functions
    WEffectModulesWidget() = delete;

    /** Draws the column with Fields */
    static void Draw(FEffectEditorData& Data, class IEditorContext& Editor, class WAssetFieldsWidget& Fields, const struct FPropertyGridContext& Context);

private:
    /** Draws the title of a part of the column, with a button that opens the menu that BuildMenu makes */
    static void DrawTitle(FEffectEditorData& Data, IEditorContext& Editor, FStringView Title, FStringView Tooltip, FUIIcon Icon, FStringView ButtonTooltip,
        const TFunction<TArray<struct FMenuItem>()>& BuildMenu);

    /** Draws the name of Group with a button that adds a module, and the modules of it */
    static void DrawGroup(FEffectEditorData& Data, IEditorContext& Editor, WAssetFieldsWidget& Fields, const FPropertyGridContext& Context, EParticleGroup Group);

    /** The name of Group, and what its modules say */
    [[nodiscard]] static FStringView GetName(EParticleGroup Group);
    [[nodiscard]] static FStringView GetTooltip(EParticleGroup Group);
};
