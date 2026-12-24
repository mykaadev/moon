#include "UI/MUIIcons.h"

#include "FileSystem/Library/FFileSystem.h"
#include "Reflection/Library/FReflection.h"
#include "UI/Library/FUIIconPictures.h"

static constexpr FLogCategory LogIcons = FLogCategory("Icons");

MUIIcons::MUIIcons(TArrayView<const FUIIconFile> Files)
{
    Icons.Emplace().Picture = FUIIconPictures::MakeMissing();
    TMap<FString, int32> ByText;
    for (const FUIIconFile& File : Files)
    {
        const int32 Place = Icons.Num();
        Icons.Emplace().File = File;
        Places.Add(FName::FromRuntime(File.Name), Place);
        ByText.Add(FString(File.Name), Place);
    }
    for (const FString& Name : FReflection::GetEnum<EUIIcon>().Names)
    {
        const int32* const Place = ByText.Find(FString::Format("UI.{}", Name));
        OwnPlaces.Add(Place != nullptr ? *Place : 0);
    }
}

uint32 MUIIcons::FindCharacter(FUIIcon Icon)
{
    if (Icon.GetOwn() != EUIIcon::None)
    {
        return FirstCharacter + static_cast<uint32>(OwnPlaces[static_cast<int32>(Icon.GetOwn())]);
    }
    if (const int32* const Place = Places.Find(Icon.GetName()))
    {
        return FirstCharacter + static_cast<uint32>(*Place);
    }
    if (!Missing.Contains(Icon.GetName()))
    {
        Missing.Add(Icon.GetName());
        FLog::Warning(LogIcons, "There is no icon '{}'. Its name is a module, a point and a PNG file in the module's Resources/Icons folder.",
            Icon.GetName().GetText());
    }
    return FirstCharacter;
}

int32 MUIIcons::FindPlace(uint32 Character) const
{
    const int32 Place = static_cast<int32>(Character) - static_cast<int32>(FirstCharacter);
    return Icons.IsValidIndex(Place) ? Place : IndexNone;
}

const FUIIconPicture& MUIIcons::GetPicture(int32 Place)
{
    FIcon& Icon = Icons[Place];
    if (!Icon.Picture.IsSet())
    {
        Icon.Stamp = Icon.File.Path.IsEmpty() ? TOptional<uint64>() : FFileSystem::GetChangeStamp(Icon.File.Path);
        TResult<FUIIconPicture> Read = ReadPicture(Icon);
        if (Read.IsError())
        {
            FLog::Warning(LogIcons, "The icon '{}' cannot be read: {}", Icon.File.Name, Read.GetError().Message);
        }
        Icon.Picture = Read.IsError() ? FUIIconPictures::MakeMissing() : Read.StealValue();
    }
    return *Icon.Picture;
}

bool MUIIcons::ForgetChanged()
{
    bool bChanged = false;
    for (FIcon& Icon : Icons)
    {
        if (Icon.Picture.IsSet() && !Icon.File.Path.IsEmpty() && FFileSystem::GetChangeStamp(Icon.File.Path) != Icon.Stamp)
        {
            Icon.Picture.Reset();
            bChanged = true;
        }
    }
    return bChanged;
}

TResult<FUIIconPicture> MUIIcons::ReadPicture(const FIcon& Icon)
{
    if (Icon.File.Path.IsEmpty())
    {
        return FUIIconPictures::Read(Icon.File.Bytes);
    }
    const TResult<TArray<uint8>> Bytes = FFileSystem::ReadBinaryFile(Icon.File.Path);
    ENGINE_RETURN_IF_ERROR(Bytes);
    return FUIIconPictures::Read(Bytes.GetValue());
}
