#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// What shows and changes one open asset in its tab; a module adds one for an asset type
class MAssetEditor
{
public: // Functions
    /** Virtual, so the tab can destroy the editor that a module made */
    virtual ~MAssetEditor() = default;

    MAssetEditor(const MAssetEditor&) = delete;
    MAssetEditor& operator=(const MAssetEditor&) = delete;

    /** Reads the asset again, after its file changed or undo wrote it */
    virtual void Read() = 0;

    /** True while there is a change that the file does not have yet */
    [[nodiscard]] virtual bool HasChange() const = 0;

    /** Writes the change into the file for undo; the text to show, or why it was dropped */
    [[nodiscard]] virtual TResult<FString> Save() = 0;

    /** True when the tab also changes Asset, another one, such as the graph of a material; undo in the tab then takes that back too */
    [[nodiscard]] virtual bool Holds([[maybe_unused]] FAssetId Asset) const { return false; }

    /** Plays the asset from its start; the text to show, or why it cannot play */
    [[nodiscard]] virtual TResult<FString> Play() { return MakeError("This asset does not play."); }

    /** Chooses the part of the asset that is called Name, such as a widget of a screen; an error when it has none */
    [[nodiscard]] virtual TResult<void> Select([[maybe_unused]] FStringView Name) { return MakeError("This asset has no parts to choose."); }

    /** Follows what changed outside, once a frame while the tab shows; nothing by default */
    virtual void Update() {}

    /** Adds what there is to know about the asset, such as its size, to the column beside the view; nothing by default */
    virtual void AddFacts([[maybe_unused]] TArray<struct FAssetFactSectionView>& Sections) const {}

    /** Draws more in the bar over the view, after the name of the asset on the same line; nothing by default */
    virtual void DrawBar() {}

    /** True when the bar has a Show menu, which chooses what the view draws */
    [[nodiscard]] virtual bool HasShowMenu() const { return false; }

    /** Draws the items of the open Show menu */
    virtual void DrawShowMenu() {}

    /** Draws the asset, Size pixels big */
    virtual void DrawView(FVector2 Size) = 0;

    /** Draws the fields of what is chosen in the column beside the view */
    virtual void DrawFields(class WAssetFieldsWidget& Fields) = 0;

    /** Draws the pictures that the view shows, once a frame after the panels, such as a 3D preview; nothing by default */
    virtual void Render([[maybe_unused]] class MRenderer& Renderer) {}

protected:
    /** An editor without an asset yet */
    MAssetEditor() = default;
};
