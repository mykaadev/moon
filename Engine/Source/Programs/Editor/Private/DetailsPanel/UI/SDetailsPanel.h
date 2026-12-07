#pragma once

#include "Common/Library/FMenus.h"
#include "CoreMinimal.h"
#include "DetailsPanel/Data/FDetailsData.h"

// The Details panel (Scene.Details), as the Main board draws it: a banner while the game
// plays; the selected entity's name, its Active switch and its id; a search over property
// names, a Changed filter and Add; then each reflected component, foldable, with the changed
// mark when its values differ from the defaults, its properties under their categories, and a
// button that removes it. Several selected entities show the components they share, and a
// selected Outliner folder its name. Beside it, World Settings (Scene.WorldSettings) edits the
// open scene's settings. It only draws; the FDetails library does the rest over FDetailsData
class SDetailsPanel final
{
public: // Functions
    /** The details of InEditor */
    explicit SDetailsPanel(class MEditor& InEditor);

    /** Registers the panel and World Settings */
    void Start();

    /** Removes them */
    void Stop();

private:
    /** Draws Details */
    void Draw();

    /** Draws the top for one entity: name, Active, id, place and prefab */
    void DrawHeader();

    /** Draws an instance's prefab, and what moves values between the two */
    void DrawPrefabBar(const FDetailsHeaderView& Header);

    /** Draws the search, Changed, Add and How Fields Map */
    void DrawToolBar();

    /** Draws how markers in code turn into fields */
    void DrawFieldMap();

    /** Draws the components of View, the property menu, and the components reflection does not describe */
    void DrawComponents(const FDetailsComponentsView& View);

    /** Draws a component's fold, switch, name and remove button; false when it was removed */
    [[nodiscard]] bool DrawComponentHeader(const FDetailsComponentView& Block);

    /** Draws Details for several selected entities */
    void DrawMany();

    /** Draws a selected Outliner folder */
    void DrawFolder();

    /** Draws World Settings */
    void DrawWorldSettings();

    /** Draws a menu that the library built, and hands what was chosen back to it */
    void DrawMenu(const TArray<FMenuItem>& Items);

    /** Shows what an action gave, when it has something to say */
    static void Notify(const FMenus::FRunResult& Result);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** Details' state */
    FDetailsData Data;
};
