#include "Platform/Objects/MLocalPipe.h"

#include <doctest/doctest.h>

// The two ends of a pipe with a name of its own
class MTestPipes final
{
public: // Functions
    /** Lets both ends send and receive for a while */
    void Pump() const
    {
        for (int32 Round = 0; Round < 5; ++Round)
        {
            (void)Server->Update();
            (void)Client->Update();
        }
    }

    /** The name */
    FString Name = MLocalPipe::MakeName("test", FString::Format("C:/Test/{}", FGuid::NewGuid()));

    /** The end that listens */
    TUniquePtr<MLocalPipe> Server = MLocalPipe::Listen(Name).StealValue();

    /** The end that connects */
    TUniquePtr<MLocalPipe> Client = MLocalPipe::Connect(Name).StealValue();
};

TEST_CASE("Two programs send each other lines over a local pipe, however long")
{
    const MTestPipes Pipes;
    Pipes.Client->WriteLine("Hello");
    Pipes.Client->WriteLine("");
    Pipes.Client->WriteLine("again");
    Pipes.Pump();
    CHECK(Pipes.Server->ReadLine().GetValue() == "Hello");
    CHECK(Pipes.Server->ReadLine().GetValue().IsEmpty());
    CHECK(Pipes.Server->ReadLine().GetValue() == "again");
    CHECK_FALSE(Pipes.Server->ReadLine().IsSet());

    // Much more than Windows keeps on the way, both ways at once
    FString Long;
    for (int32 Index = 0; Index < 100000; ++Index)
    {
        Long.Append("0123456789");
    }
    Pipes.Client->WriteLine(Long);
    Pipes.Server->WriteLine(Long);
    TOptional<FString> There;
    TOptional<FString> Back;
    for (int32 Round = 0; Round < 1000 && (!There.IsSet() || !Back.IsSet()); ++Round)
    {
        Pipes.Pump();
        There = There.IsSet() ? There : Pipes.Server->ReadLine();
        Back = Back.IsSet() ? Back : Pipes.Client->ReadLine();
    }
    CHECK((There.IsSet() && There.GetValue() == Long));
    CHECK((Back.IsSet() && Back.GetValue() == Long));
}

TEST_CASE("A local pipe has one program at each end, and notices when the other leaves")
{
    MTestPipes Pipes;
    CHECK(MLocalPipe::Exists(Pipes.Name));
    CHECK(MLocalPipe::Listen(Pipes.Name).IsError());
    CHECK(MLocalPipe::Connect(Pipes.Name).IsError());
    Pipes.Pump();

    // The last line of one that leaves still arrives
    Pipes.Client->WriteLine("Bye");
    (void)Pipes.Client->Update();
    Pipes.Client.Reset();
    (void)Pipes.Server->Update();
    CHECK(Pipes.Server->ReadLine().GetValue() == "Bye");
    CHECK_FALSE(Pipes.Server->Update());

    // The next one can come
    Pipes.Client = MLocalPipe::Connect(Pipes.Name).StealValue();
    Pipes.Client->WriteLine("New");
    Pipes.Pump();
    CHECK(Pipes.Server->ReadLine().GetValue() == "New");
    Pipes.Server.Reset();
    CHECK_FALSE(Pipes.Client->Update());
    CHECK_FALSE(MLocalPipe::Exists(Pipes.Name));
    CHECK(MLocalPipe::Connect(Pipes.Name).IsError());
}

TEST_CASE("The name of a pipe is the same for each way to write a folder, and another one for another folder")
{
    CHECK(MLocalPipe::MakeName("test", "C:/Games/Moon/Content") == MLocalPipe::MakeName("test", "c:\\games\\Moon\\Bin\\..\\content"));
    CHECK(MLocalPipe::MakeName("test", "C:/Games/Moon") != MLocalPipe::MakeName("test", "C:/Games/Sun"));
    CHECK(MLocalPipe::MakeName("test", "C:/Games/Moon") != MLocalPipe::MakeName("other", "C:/Games/Moon"));
}
