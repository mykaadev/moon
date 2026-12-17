#include "UI/Library/FUIFontFiles.h"

static constexpr uint8 InterRegularData[] = {
#embed "../../../Resources/Fonts/Inter-Regular.ttf"
};

static constexpr uint8 InterSemiBoldData[] = {
#embed "../../../Resources/Fonts/Inter-SemiBold.ttf"
};

static constexpr uint8 MonoData[] = {
#embed "../../../Resources/Fonts/JetBrainsMono-Regular.ttf"
};

TArrayView<const uint8> FUIFontFiles::GetText()
{
    return InterRegularData;
}

TArrayView<const uint8> FUIFontFiles::GetStrong()
{
    return InterSemiBoldData;
}

TArrayView<const uint8> FUIFontFiles::GetMono()
{
    return MonoData;
}

TArray<TArrayView<const uint8>> FUIFontFiles::GetAll()
{
    return {GetText(), GetStrong(), GetMono()};
}
