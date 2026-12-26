#include "Animation/AnimationSets/Libraries/LAnimationSetsLibrary.h"
#include "Animation/AnimationSets/Types/AnimationNotifies.h"
#include "Animation/Animators/Components/CAnimationLayerComponent.h"
#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MAnimationTest.h"
#include "World/Types/FScenePlane.h"

/** A Name notify at Start that lasts Length seconds */
static FSequenceNotify MakeNotify(FStringView Name, float Start, float Length = 0.0f)
{
    FSequenceNotify Notify;
    Notify.Start = Start;
    Notify.Length = Length;
    Notify.Value.Set<FNameNotify>().Name = FString(Name);
    return Notify;
}

TEST_CASE("Animation: the nearest direction wins, and one between two stays")
{
    FAnimationSequence Sequence;
    Sequence.Directions = 4;
    CHECK(LAnimationSetsLibrary::FindDirection(Sequence, FVector2(1.0f, 0.1f), 3) == 0);
    CHECK(LAnimationSetsLibrary::FindDirection(Sequence, FVector2(0.1f, 1.0f), 0) == 1);
    CHECK(LAnimationSetsLibrary::FindDirection(Sequence, FVector2(-1.0f, 0.0f), 0) == 2);
    CHECK(LAnimationSetsLibrary::FindDirection(Sequence, FVector2(0.0f, -1.0f), 0) == 3);

    // Exactly between right and up it stays at either, and without a way it stays too
    CHECK(LAnimationSetsLibrary::FindDirection(Sequence, FVector2(1.0f, 1.0f), 0) == 0);
    CHECK(LAnimationSetsLibrary::FindDirection(Sequence, FVector2(1.0f, 1.0f), 1) == 1);
    CHECK(LAnimationSetsLibrary::FindDirection(Sequence, FVector2(1.0f, -1.0f), 0) == 0);
    CHECK(LAnimationSetsLibrary::FindDirection(Sequence, FVector2(1.0f, -1.0f), 3) == 3);
    CHECK(LAnimationSetsLibrary::FindDirection(Sequence, FVector2(), 2) == 2);

    // The first direction can point anywhere: here left and right start at up
    Sequence.Directions = 2;
    Sequence.FirstAngle = 90.0f;
    CHECK(LAnimationSetsLibrary::FindDirection(Sequence, FVector2(0.0f, 1.0f), 1) == 0);
    CHECK(LAnimationSetsLibrary::FindDirection(Sequence, FVector2(0.0f, -1.0f), 0) == 1);
    Sequence.Directions = 1;
    CHECK(LAnimationSetsLibrary::FindDirection(Sequence, FVector2(0.0f, -1.0f), 5) == 0);
}

TEST_CASE("Animation: an Animator plays a sequence on its sprite, and tells what happens")
{
    MAnimationTest Test;
    FAnimationSet Set;
    FAnimationSequence& Walk = Set.Sequences.Emplace(MAnimationTest::MakeSequence("Walk", Test.AddFlipbook("Walk", 4, "Last")));
    Walk.Notifies.Add(MakeNotify("Step", 0.2f));
    Walk.Notifies.Add(MakeNotify("Zero", 0.0f));
    Walk.Notifies.Add(MakeNotify("Range", 0.1f, 0.2f));
    Set.Sequences.Add(MAnimationTest::MakeSequence("Wave", Test.AddFlipbook("Wave", 2), false));
    const FEntity Hero = Test.Begin(Test.AddSet("Hero", Set));
    BAnimationListenerBehavior& Listener = MAnimationTest::Listen(Hero);

    // The first sequence of the set, at its first frame, as large as its piece
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk0");
    CHECK(Hero.GetComponent<CSpriteComponent>().bSizeFromPiece);
    CHECK(Listener.Take() == "start:Walk Zero ");
    Test.World->FixedUpdate(0.1f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk1");
    CHECK(Listener.Take() == "Range ");
    Test.World->FixedUpdate(0.1f);
    CHECK(Listener.Take() == "Step ");
    Test.World->FixedUpdate(0.1f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk3");
    CHECK(Listener.Take() == "-Range Last ");
    Test.World->FixedUpdate(0.1f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk0");
    CHECK(Listener.Take() == "Zero loop:Walk ");

    // Asking for the same one again changes nothing, and another one ends what lasts
    CHECK(LAnimatorsLibrary::Play(Hero, "Walk"));
    Test.World->FixedUpdate(0.1f);
    CHECK(LAnimatorsLibrary::GetNow(Hero).Rounds == 1);
    CHECK(Listener.Take() == "Range ");
    CHECK(LAnimatorsLibrary::Play(Hero, "Wave"));
    Test.World->FixedUpdate(0.1f);
    CHECK(Listener.Take() == "start:Wave -Range ");
    CHECK(MAnimationTest::GetPiece(Hero) == "Wave1");
    Test.World->FixedUpdate(0.5f);
    CHECK(Listener.Take() == "done:Wave ");
    Test.World->FixedUpdate(0.5f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Wave1");
    CHECK(LAnimatorsLibrary::GetNow(Hero).bDone);
    CHECK(Listener.Take().IsEmpty());
    CHECK(LAnimatorsLibrary::Restart(Hero, "Wave"));
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Wave0");
    CHECK(Listener.Take() == "start:Wave ");

    // A name that the set does not have leaves what plays
    CHECK(LAnimatorsLibrary::Play(Hero, "Wawe"));
    Test.World->FixedUpdate(0.05f);
    CHECK(LAnimatorsLibrary::GetNow(Hero).Sequence == "Wave");
}

TEST_CASE("Animation: backwards, a long step and the end of a sequence lose no notify")
{
    MAnimationTest Test;
    FAnimationSet Set;
    FAnimationSequence& Walk = Set.Sequences.Emplace(MAnimationTest::MakeSequence("Walk", Test.AddFlipbook("Walk", 4)));
    Walk.Notifies.Add(MakeNotify("A", 0.1f));
    Walk.Notifies.Add(MakeNotify("B", 0.3f));
    Walk.Notifies.Add(MakeNotify("Range", 0.15f, 0.1f));
    FAnimationSequence& Fall = Set.Sequences.Emplace(MAnimationTest::MakeSequence("Fall", Test.AddFlipbook("Fall", 2), false));
    Fall.Notifies.Add(MakeNotify("End", 9.0f));
    Fall.Notifies.Add(MakeNotify("Rest", 0.1f, 5.0f));
    const FEntity Hero = Test.Begin(Test.AddSet("Hero", Set));
    BAnimationListenerBehavior& Listener = MAnimationTest::Listen(Hero);
    CHECK(LAnimatorsLibrary::Play(Hero, "Walk", -1.0f));
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk3");
    CHECK(Listener.Take() == "start:Walk ");
    Test.World->FixedUpdate(0.4f);
    CHECK(Listener.Take() == "B Range -Range A loop:Walk ");

    // A step longer than the round has everything once
    CHECK(LAnimatorsLibrary::Restart(Hero, "Walk"));
    Test.World->FixedUpdate(1.15f);
    CHECK(Listener.Take() == "start:Walk A Range -Range B loop:Walk ");
    CHECK(LAnimatorsLibrary::GetNow(Hero).Rounds == 2);

    // What lies after the end happens at the end, and a range ends there
    CHECK(LAnimatorsLibrary::Play(Hero, "Fall"));
    Test.World->FixedUpdate(0.15f);
    CHECK(Listener.Take() == "start:Fall Rest ");
    Test.World->FixedUpdate(0.15f);
    CHECK(Listener.Take() == "End -Rest done:Fall ");
}

TEST_CASE("Animation: directions, mirrored pictures, layers and skins")
{
    MAnimationTest Test;
    FAnimationSet Set;
    Set.Layers = {FString("Body"), FString("Sword")};
    FAnimationSequence& Walk = Set.Sequences.Emplace(MAnimationTest::MakeSequence("Walk", Test.AddFlipbook("Right", 4)));
    Walk.Directions = 2;
    FSequencePicture Left = Walk.Pictures[0];
    Left.Direction = 1;
    Left.bMirror = true;
    Left.Offset = FVector2(3.0f, 0.0f);
    Walk.Pictures.Add(Left);
    FSequencePicture& Sword = Walk.Pictures.Emplace();
    Sword.Layer = "Sword";
    Sword.Flipbook = Test.AddFlipbook("Sword", 2);
    FSequencePicture& Behind = Walk.Pictures.Emplace();
    Behind = Walk.Pictures[2];
    Behind.Direction = 1;
    Behind.Order = -2;
    FSequenceNotify& Reach = Walk.Notifies.Emplace();
    Reach.Length = 0.4f;
    Reach.Value.Set<FBoxNotify>().Middle = FVector2(40.0f, 10.0f);
    Set.Sequences.Add(MAnimationTest::MakeSequence("Idle", Test.AddFlipbook("Idle", 1)));
    const FAssetId Main = Test.AddSet("Hero", Set);
    FAnimationSet Axe;
    Axe.Sequences.Add(MAnimationTest::MakeSequence("Walk", Test.AddFlipbook("Axe", 8)));
    Axe.Sequences[0].Pictures[0].Layer = "Sword";
    const FAssetId AxeSet = Test.AddSet("AxeSet", Axe);
    const FEntity Hero = Test.Begin(Main);
    const FEntity Hand = Test.World->CreateEntity("Hand");
    Hand.AddComponent<CSpriteComponent>();
    Hand.AddComponent<CAnimationLayerComponent>().Layer = "Sword";
    REQUIRE(Hand.SetParent(Hero));
    Hero.EditComponent<CSpriteComponent>().DrawOrder = 10;
    Hero.EditComponent<CTransformComponent>().Local.Rotation = FScenePlane::Of(*Test.World).FromPlaneAngle(0.0f);

    // Another number of frames spreads over the same time
    Test.World->FixedUpdate(0.25f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Right2");
    CHECK(MAnimationTest::GetPiece(Hand) == "Sword1");
    CHECK(Hand.GetComponent<CSpriteComponent>().bWithParent);
    CHECK(Hand.GetComponent<CSpriteComponent>().DrawOrder > 0);
    const TArray<FAnimatorBox> Boxes = LAnimatorsLibrary::FindBoxes(Hero, "Hit");
    REQUIRE(Boxes.Num() == 1);
    CHECK(Boxes[0].Middle.X == doctest::Approx(40.0f));

    // A turn keeps the time, and mirrors the picture and the box
    LAnimatorsLibrary::Face(Hero, FVector2(-1.0f, 0.0f));
    Test.World->FixedUpdate(0.01f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Right2");
    CHECK(Hero.GetComponent<CSpriteComponent>().bMirror);
    CHECK(Hero.GetComponent<CSpriteComponent>().Offset == FVector2(3.0f, 0.0f));
    CHECK(Hand.GetComponent<CSpriteComponent>().DrawOrder < 0);
    CHECK(LAnimatorsLibrary::FindBoxes(Hero, "Hit")[0].Middle.X == doctest::Approx(-40.0f));

    // A skin for one layer, and off again
    LAnimatorsLibrary::Dress(Hero, "Sword", AxeSet);
    Test.World->FixedUpdate(0.0f);
    CHECK(MAnimationTest::GetPiece(Hand) == "Axe5");
    CHECK(MAnimationTest::GetPiece(Hero) == "Right2");
    LAnimatorsLibrary::Dress(Hero, "Sword", FAssetId());
    Test.World->FixedUpdate(0.0f);
    CHECK(MAnimationTest::GetPiece(Hand) == "Sword1");

    // A sequence without the layer hides it
    CHECK(LAnimatorsLibrary::Play(Hero, "Idle"));
    Test.World->FixedUpdate(0.01f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Idle0");
    CHECK_FALSE(Hand.GetComponent<CSpriteComponent>().Texture.IsValid());

    // The picture outside of play is that of the first sequence
    CSpriteComponent Shown;
    Hero.EditComponent<CAnimatorComponent>().Sequence = FString();
    CHECK(LAnimatorsLibrary::ShowAt(Hand, 0.25f, Test.GetSession(), Shown));
    CHECK(Shown.Piece == "Sword1");
}

TEST_CASE("Animation: a set has all of its base, and changes only what it names")
{
    MAnimationTest Test;
    FAnimationSet Base;
    FAnimationSequence& Walk = Base.Sequences.Emplace(MAnimationTest::MakeSequence("Walk", Test.AddFlipbook("Right", 2)));
    Walk.Directions = 2;
    Walk.Notifies.Add(MakeNotify("Step", 0.0f));
    Walk.Pictures.Emplace().Flipbook = Test.AddFlipbook("Left", 2);
    Walk.Pictures[1].Direction = 1;
    Base.Sequences.Add(MAnimationTest::MakeSequence("Idle", Test.AddFlipbook("Idle", 2)));
    FAnimationSet Red;
    Red.Base = Test.AddSet("Base", Base);
    FAnimationSequence& RedWalk = Red.Sequences.Emplace(MAnimationTest::MakeSequence("Walk", Test.AddFlipbook("Red", 2)));
    RedWalk.Directions = 2;
    const FEntity Hero = Test.Begin(Test.AddSet("RedSet", Red));
    BAnimationListenerBehavior& Listener = MAnimationTest::Listen(Hero);
    CHECK(LAnimatorsLibrary::Play(Hero, "Walk"));
    Test.World->FixedUpdate(0.01f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Red0");
    CHECK(Listener.Take() == "start:Walk Step ");
    LAnimatorsLibrary::Face(Hero, FVector2(-1.0f, 0.0f));
    Test.World->FixedUpdate(0.01f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Left0");
    CHECK(LAnimatorsLibrary::Play(Hero, "Idle"));
    Test.World->FixedUpdate(0.01f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Idle0");
}

TEST_CASE("Animation: a set that is its own base is used without one")
{
    MAnimationTest Test;
    FAnimationSet Set;
    Set.Sequences.Add(MAnimationTest::MakeSequence("Idle", Test.AddFlipbook("Idle", 1)));
    Set.Base = FAssetId::New();
    const FEntity Hero = Test.Begin(Test.AddSet("Loop", Set, Set.Base));
    Test.World->FixedUpdate(0.01f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Idle0");
    CHECK_FALSE(LAnimatorsLibrary::Play(FEntity(Test.World->CreateEntity("Rock")), "Idle"));
}

TEST_CASE("Animators: a picture with an order lies between two layers")
{
    FAnimationSet Set;
    Set.Layers = {"Body", "Arms", "Weapon"};
    FSequencePicture Moved;
    const auto GetPart = [&Set, &Moved](FStringView Layer, int32 Order)
    {
        Moved.Order = Order;
        return LAnimationSetsLibrary::GetPart(Set, Layer, &Moved);
    };
    CHECK(LAnimationSetsLibrary::GetPart(Set, "Body", nullptr) == 0);
    CHECK(GetPart("Arms", 0) < GetPart("Weapon", 0));

    // One to the back is behind the layer before it, and in front of the one before that
    CHECK(GetPart("Weapon", -1) < GetPart("Arms", 0));
    CHECK(GetPart("Weapon", -1) > GetPart("Body", 0));
    CHECK(GetPart("Weapon", -2) < GetPart("Body", 0));
    CHECK(GetPart("Body", 1) > GetPart("Arms", 0));
    CHECK(GetPart("Body", 1) < GetPart("Weapon", 0));
}
