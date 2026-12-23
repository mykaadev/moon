#include "Commands/MFreePaths.h"

#include "Commands/Data/FNumberedName.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"

FString MFreePaths::Take(FStringView Directory, FStringView Base, FStringView Extension)
{
    const auto IsTaken = [this](const FString& Path)
    {
        return Given.Contains(Path.ToLower()) || FFileSystem::Exists(Path);
    };
    FString Path = FPath::Combine(Directory, FString::Format("{}{}", Base, Extension));
    if (IsTaken(Path))
    {
        // A number at the end of the name counts on from there
        const FNumberedName Parts(Base, '_');
        const auto GetPath = [&Parts, Directory, Extension](int32 Number)
        {
            return FPath::Combine(Directory, FString::Format("{}_{}{}", Parts.Stem, Number, Extension));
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
