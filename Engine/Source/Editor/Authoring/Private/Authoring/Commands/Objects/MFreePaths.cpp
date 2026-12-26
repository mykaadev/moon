#include "Authoring/Commands/Objects/MFreePaths.h"

#include "Authoring/Commands/Types/FNumberedName.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"

FString MFreePaths::Take(FStringView Directory, FStringView Base, FStringView Extension)
{
    const auto IsTaken = [this](const FString& Path)
    {
        return Given.Contains(Path.ToLower()) || LFileSystemLibrary::Exists(Path);
    };
    FString Path = LPathLibrary::Combine(Directory, FString::Format("{}{}", Base, Extension));
    if (IsTaken(Path))
    {
        // A number at the end of the name counts on from there
        const FNumberedName Parts(Base, '_');
        const auto GetPath = [&Parts, Directory, Extension](int32 Number)
        {
            return LPathLibrary::Combine(Directory, FString::Format("{}_{}{}", Parts.Stem, Number, Extension));
        };
        FTakenNumbers& Taken = TakenNumbers.FindOrAdd(FString::Format("{}/{}/{}", Directory, Parts.Stem, Extension));
        Path = GetPath(Taken.Take(Parts.Number + 1, [&IsTaken, &GetPath](int32 Number)
        {
            return IsTaken(GetPath(Number));
        }));
    }
    Given.Add(Path.ToLower());
    return Path;
}
