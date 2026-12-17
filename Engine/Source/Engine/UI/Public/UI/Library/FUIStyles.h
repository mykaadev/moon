#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIButtonColors.h"
#include "UI/Data/FUIChipColors.h"
#include "UI/Data/FUIStyle.h"

// Makes the UI's look, and picks colors from it
class FUIStyles final
{
public: // Functions
    FUIStyles() = delete;

    /** The default look at Density, with Scale on top of the display scale */
    [[nodiscard]] static FUIStyle Make(EUIDensity Density = EUIDensity::Compact, float Scale = 1.0f);

    /** The sizes of Density */
    [[nodiscard]] static FUIMetrics GetMetrics(EUIDensity Density);

    /** Style's text color of Tone */
    [[nodiscard]] static FColor GetToneColor(const FUIStyle& Style, EUITone Tone);

    /** Style's fill and text colors of a chip or tag in Tone */
    [[nodiscard]] static FUIChipColors GetChipColors(const FUIStyle& Style, EUITone Tone);

    /** The background color of Surface */
    [[nodiscard]] static FColor GetSurfaceColor(const FUIStyle& Style, EUISurface Surface);

    /** The fill, border and text colors of a button of the type Type */
    [[nodiscard]] static FUIButtonColors GetButtonColors(const FUIStyle& Style, EUIButton Type);

    /** Style's color of Hue */
    [[nodiscard]] static FColor GetHueColor(const FUIStyle& Style, EUIHue Hue);

    /** The character of Icon in the icon font, or 0 for no icon */
    [[nodiscard]] static uint32 GetIconGlyph(EUIIcon Icon);

    /** The icon that goes with a message of Tone */
    [[nodiscard]] static EUIIcon GetMessageIcon(EUITone Tone);

    /** The tone a notification of Type is shown in */
    [[nodiscard]] static EUITone GetNotifyTone(EUINotify Type);

    /** The densities people can choose, in menu order */
    [[nodiscard]] static TArrayView<const EUIDensity> GetDensities();

    /** The name of Density, as settings and menus write it, such as "Comfortable" */
    [[nodiscard]] static FStringView GetDensityName(EUIDensity Density);

    /** The density named Name, compared without regard to case; empty for an unknown name */
    [[nodiscard]] static TOptional<EUIDensity> FindDensity(FStringView Name);

    /** The user scales people can choose, in menu order, such as 1.25 */
    [[nodiscard]] static TArrayView<const float> GetScales();

public: // Variables
    /** The smallest user scale */
    static constexpr float MinScale = 0.5f;

    /** The largest user scale */
    static constexpr float MaxScale = 3.0f;

private: // Variables
    /** The densities people can choose, in menu order */
    static constexpr EUIDensity Densities[] = {EUIDensity::Compact, EUIDensity::Comfortable};

    /** The user scales people can choose, in menu order */
    static constexpr float Scales[] = {1.0f, 1.25f, 1.5f};

    /** The character of each icon in the icon font, in the order of the icons */
    static constexpr uint16 IconGlyphs[] = {
        0x0000, // None
        0xE13C, // Play
        0xE12E, // Pause
        0xE160, // SkipForward
        0xE167, // Square
        0xE1C3, // MousePointer
        0xE121, // Move
        0xE149, // RotateCw
        0xE2EC, // Scaling
        0xE061, // Box
        0xE529, // Layers
        0xE110, // Map
        0xE0D7, // Folder
        0xE247, // FolderOpen
        0xE0F6, // Image
        0xE122, // Music
        0xE151, // Search
        0xE102, // Link
        0xE10B, // Lock
        0xE148, // RotateCcw
        0xE1BB, // Bot
        0xE193, // TriangleAlert
        0xE06C, // Check
        0xE129, // Package
        0xE154, // Settings
        0xE13D, // Plus
        0xE1B2, // X
        0xE06E, // ChevronLeft
        0xE06F, // ChevronRight
        0xE06D, // ChevronDown
        0xE0C0, // File
        0xE0EC, // Hammer
        0xE11E, // Moon
        0xE05F, // BookOpen
        0xE207, // LayoutTemplate
        0xE0D9, // FolderPlus
        0xE18E, // Trash
        0xE09E, // Copy
        0xE0BA, // Eye
        0xE0BB, // EyeOff
        0xE0F9, // Info
        0xE077, // CircleAlert
        0xE226, // CircleCheck
        0xE0DC, // Funnel
        0xE181, // Terminal
        0xE145, // RefreshCw
        0xE0B9, // ExternalLink
        0xE0B6, // Ellipsis
        0xE093, // Code
        0xE084, // CircleX
        0xE1F5, // History
        0xE14D, // Save
        0xE2A1, // Undo
        0xE2A0, // Redo
        0xE0E9, // Grid
        0xE112, // Maximize
        0xE11A, // Minimize
        0xE0F5, // House
        0xE176, // Star
        0xE0DF, // Gamepad
        0xE36A, // Braces
        0xE1DD, // Palette
        0xE0D0, // Film
        0xE198, // Type
        0xE471, // LayoutPanelTop
    };
};
