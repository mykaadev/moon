#include "Core/Packing/Libraries/LProgramKeyLibrary.h"

#if defined(_WIN32)
    #include <windows.h>
#endif

TOptional<FPackKey> LProgramKeyLibrary::Find()
{
#if defined(_WIN32)
    const HRSRC Place = FindResourceW(nullptr, MAKEINTRESOURCEW(ResourceId), MAKEINTRESOURCEW(ResourceType));
    if (Place == nullptr || SizeofResource(nullptr, Place) != static_cast<DWORD>(FPackKey::ByteCount))
    {
        return {};
    }
    const uint8* const Bytes = static_cast<const uint8*>(LockResource(LoadResource(nullptr, Place)));
    if (Bytes == nullptr)
    {
        return {};
    }
    FPackKey Key;
    for (int32 Index = 0; Index < FPackKey::ByteCount; ++Index)
    {
        Key.Bytes[Index] = static_cast<uint8>(Bytes[Index] ^ static_cast<uint8>(Mask + Index));
    }
    return Key;
#else
    return {};
#endif
}
