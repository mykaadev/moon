#pragma once

#include "AssetId.h"
#include "CoreMinimal.h"

// The Content Browser panel (Assets.ContentBrowser): the project's assets as tiles, a picture
// for each texture, with a search by path. Double-clicking a texture places it as a sprite in
// the middle of the view
//
// Owner of:   the search text, the selected asset, the textures it shows as pictures
// Writes:     Start, Stop
// Reads:      nothing
// Events:     none
// Uses:       the editor, the asset manager, the UI layer
// Saved:      nothing
class SContentBrowserPanel final
{
public: // Functions
    /** The content browser of InEditor */
    explicit SContentBrowserPanel(class MEditor& InEditor);

    /** Releases the pictures */
    ~SContentBrowserPanel();

    SContentBrowserPanel(const SContentBrowserPanel&) = delete;
    SContentBrowserPanel& operator=(const SContentBrowserPanel&) = delete;

    /** Registers the panel */
    void Start();

    /** Removes the panel and lets the pictures go */
    void Stop();

    /** Draws the content: in its panel, and in the drawer's Content tab */
    void Draw();

private:
    /** Draws one asset as a tile Width pixels wide; true when it was double-clicked */
    [[nodiscard]] bool DrawTile(const struct FAssetEntry& Entry, float Width);

    /** Adds an entity in the middle of the view with a sprite of the texture Entry, Size centimeters: in the edit world as one transaction of commands, in the play world at once */
    void PlaceSprite(const struct FAssetEntry& Entry, FVector2 Size);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** Text that the paths must contain */
    FString Search;

    /** The selected asset */
    FAssetId Selected;

    /** The textures shown as pictures, kept while the panel exists */
    TMap<FAssetId, TSharedPtr<class MTexture>> Pictures;
};
