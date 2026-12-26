#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Style/Types/FUIIcon.h"
#include "UI/Types/FUIIconFile.h"
#include "UI/Types/FUIIconPicture.h"

// The icons that the UI draws. Each is a character of the fonts of tools, so it can stand in any text, whose picture is
// read from its file when it is first drawn
class MUIIcons final
{
public: // Functions
    /** Knows the icons of Files and reads none yet */
    explicit MUIIcons(TArrayView<const FUIIconFile> Files);

    /** The character of Icon; for an icon that there is no file of, the one of an empty frame, and the log says so once */
    [[nodiscard]] uint32 FindCharacter(FUIIcon Icon);

    /** The place of Character's icon, or IndexNone for a character that is no icon */
    [[nodiscard]] int32 FindPlace(uint32 Character) const;

    /** The picture of the icon at Place, read now when nothing drew it before */
    [[nodiscard]] const FUIIconPicture& GetPicture(int32 Place);

    /** Forgets the pictures whose files changed since they were read; true when there was one */
    [[nodiscard]] bool ForgetChanged();

private:
    // An icon and what was read of it
    struct FIcon final
    {
        /** Its file */
        FUIIconFile File;

        /** Its picture, when it was read */
        TOptional<FUIIconPicture> Picture;

        /** When its file last changed as it was read */
        TOptional<uint64> Stamp;
    };

    /** Reads the picture of Icon */
    [[nodiscard]] static TResult<FUIIconPicture> ReadPicture(const FIcon& Icon);

private: // Variables
    /** The first character of icons, where no letter is */
    static constexpr uint32 FirstCharacter = 0xE000;

    /** The icons, after the frame for one that is missing */
    TArray<FIcon> Icons;

    /** The place of each icon, by its name */
    TMap<FName, int32> Places;

    /** The place of each of the engine's own icons, in their order */
    TArray<int32> OwnPlaces;

    /** The names that were asked for and that no icon has */
    TSet<FName> Missing;
};
