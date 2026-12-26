#include "UI/Libraries/LUIFontFilesLibrary.h"

static constexpr uint8 InterRegularData[] = {
#embed "../../../Resources/Fonts/Inter-Regular.ttf"
};

static constexpr uint8 InterSemiBoldData[] = {
#embed "../../../Resources/Fonts/Inter-SemiBold.ttf"
};

static constexpr uint8 MonoData[] = {
#embed "../../../Resources/Fonts/JetBrainsMono-Regular.ttf"
};

TArrayView<const uint8> LUIFontFilesLibrary::GetText()
{
    return InterRegularData;
}

TArrayView<const uint8> LUIFontFilesLibrary::GetStrong()
{
    return InterSemiBoldData;
}

TArrayView<const uint8> LUIFontFilesLibrary::GetMono()
{
    return MonoData;
}

TArray<TArrayView<const uint8>> LUIFontFilesLibrary::GetAll()
{
    return {GetText(), GetStrong(), GetMono()};
}
