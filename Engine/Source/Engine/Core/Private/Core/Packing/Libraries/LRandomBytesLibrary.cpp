#include "Core/Packing/Libraries/LRandomBytesLibrary.h"

#if defined(_WIN32)
    #include <windows.h>

    #include <bcrypt.h>
#else
    #include <fstream>
#endif

bool LRandomBytesLibrary::Fill(TArrayView<uint8> Out)
{
#if defined(_WIN32)
    return BCryptGenRandom(nullptr, Out.GetData(), static_cast<ULONG>(Out.Num()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) >= 0;
#else
    std::ifstream Random("/dev/urandom", std::ios::binary);
    return static_cast<bool>(Random.read(reinterpret_cast<char*>(Out.GetData()), Out.Num()));
#endif
}
