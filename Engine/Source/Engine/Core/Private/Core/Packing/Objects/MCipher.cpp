#include "Core/Packing/Objects/MCipher.h"

#include "Core/Misc/Libraries/LMemoryLibrary.h"

#if defined(_WIN32)
    #include <windows.h>

    #include <bcrypt.h>
#endif

MCipher::MCipher(const FPackKey& InKey)
    : Key(InKey)
{
}

TResult<TUniquePtr<MCipher>> MCipher::Create(const FPackKey& Key)
{
    TUniquePtr<MCipher> Cipher(new MCipher(Key));
    void* const Handle = Cipher->TakeHandle();
    if (Handle == nullptr)
    {
        return MakeError("This computer cannot encrypt or decrypt with AES.");
    }
    Cipher->GiveHandle(Handle);
    return Cipher;
}

MCipher::~MCipher()
{
#if defined(_WIN32)
    for (void* const Handle : Handles)
    {
        BCryptDestroyKey(Handle);
    }
#endif
}

void* MCipher::TakeHandle() const
{
    {
        const MScopeLock Lock(Mutex);
        if (!Handles.IsEmpty())
        {
            void* const Handle = Handles.Last();
            Handles.Pop();
            return Handle;
        }
    }
#if defined(_WIN32)
    BCRYPT_KEY_HANDLE Made = nullptr;
    FPackKey Copy = Key;
    if (BCryptGenerateSymmetricKey(BCRYPT_AES_GCM_ALG_HANDLE, &Made, nullptr, 0, &Copy.Bytes[0], static_cast<ULONG>(FPackKey::ByteCount), 0) < 0)
    {
        return nullptr;
    }
    return Made;
#else
    return nullptr;
#endif
}

void MCipher::GiveHandle(void* Handle) const
{
    const MScopeLock Lock(Mutex);
    Handles.Add(Handle);
}

bool MCipher::Seal(uint64 Salt, uint32 Number, TArrayView<uint8> Bytes, FTag& OutTag) const
{
    return Run(true, Salt, Number, Bytes, OutTag);
}

bool MCipher::Open(uint64 Salt, uint32 Number, TArrayView<uint8> Bytes, const FTag& Tag) const
{
    FTag Copy = Tag;
    return Run(false, Salt, Number, Bytes, Copy);
}

bool MCipher::Run([[maybe_unused]] bool bSeal, [[maybe_unused]] uint64 Salt, [[maybe_unused]] uint32 Number, [[maybe_unused]] TArrayView<uint8> Bytes, [[maybe_unused]] FTag& Tag) const
{
#if defined(_WIN32)
    void* const Handle = TakeHandle();
    if (Handle == nullptr)
    {
        return false;
    }
    uint8 Nonce[12];
    LMemoryLibrary::Copy(Nonce, &Salt, sizeof(Salt));
    LMemoryLibrary::Copy(Nonce + sizeof(Salt), &Number, sizeof(Number));
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO Mode;
    BCRYPT_INIT_AUTH_MODE_INFO(Mode);
    Mode.pbNonce = Nonce;
    Mode.cbNonce = sizeof(Nonce);
    Mode.pbTag = &Tag[0];
    Mode.cbTag = 16;
    const ULONG Count = static_cast<ULONG>(Bytes.Num());
    ULONG Done = 0;
    const NTSTATUS Status = bSeal ? BCryptEncrypt(Handle, Bytes.GetData(), Count, &Mode, nullptr, 0, Bytes.GetData(), Count, &Done, 0)
                                  : BCryptDecrypt(Handle, Bytes.GetData(), Count, &Mode, nullptr, 0, Bytes.GetData(), Count, &Done, 0);
    GiveHandle(Handle);
    return Status >= 0 && Done == Count;
#else
    return false;
#endif
}
