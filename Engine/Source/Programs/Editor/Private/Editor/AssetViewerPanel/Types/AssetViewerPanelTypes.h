#pragma once

#include "Core/CoreMinimal.h"

// What an item of an asset tab's ⋯ menu does to the shown asset
enum class EAssetViewerAction : uint8
{
    CopyPath,        // Puts its path in Content on the clipboard
    ShowInFileManager, // Opens the folder that holds its file
    OpenInApp,       // Opens its file in the app the system picks
};
