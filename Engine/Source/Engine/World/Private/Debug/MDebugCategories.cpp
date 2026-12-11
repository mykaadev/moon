#include "Debug/MDebugCategories.h"

void MDebugCategories::Register(const FDebugCategory& Category)
{
    CheckRegister(FName::FromRuntime(Category.Name), nullptr, {});
    const bool bFound = Categories.ContainsByPredicate([&Category](const FDebugCategory& Found)
    {
        return Found.Name.Equals(Category.Name, ECaseSensitivity::Insensitive);
    });
    if (!bFound)
    {
        Categories.Add(Category);
    }
}
