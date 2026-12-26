#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/TestsPanel/Types/FTestsData.h"

// Draws the panel of MTestsTool
class WTestsPanelWidget final
{
public: // Functions
    /** Draws for MTestsTool, which holds what this refers to */
    WTestsPanelWidget(class MEditor& InEditor, FTestsData& InData);

    /** Draws the panel */
    void Draw();

private: // Functions
    /** The run buttons, whose tests, the search and how it went */
    void DrawBar();

    /** The tests, each group under its name */
    void DrawTests(FVector2 Size);

    /** The row of a group: a tick for all of it, and how many failed */
    void DrawGroup(FStringView Group);

    /** The row of a test */
    void DrawTest(FTestEntry& Test);

    /** Why the chosen test failed, and where to look */
    void DrawDetails(FVector2 Size);

    /** What a failed test wrote, from the first error on */
    static void DrawOutput(const FTestEntry& Test);

    /** The two pictures of a picture test side by side, and what differs */
    void DrawPictures(const FTestPictures& Pictures);

    /** Runs the tests of Pick, and tells when it cannot */
    void Run(ETestPick Pick);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The tests and the run */
    FTestsData& Data;
};
