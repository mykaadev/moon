#pragma once

#include "Core/Math/Types/FCurve.h"
#include "Particles/Types/FParticleGradient.h"
#include "Particles/Types/FParticleModule.h"
#include "Particles/Types/FParticleNumber.h"

// The modules that come with the engine

// Particles that keep coming
struct MSTRUCT(DisplayName("Rate"), Tooltip("Particles that keep coming")) FParticleRateModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, DisplayName("Each Second"), Tooltip("How many appear each second"))
    FParticleNumber PerSecond = 20.0f;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Appear; }
    [[nodiscard]] FParticleBirths Appear(const FParticleMoment& Moment) const override;
};

// Many particles in one moment
struct MSTRUCT(DisplayName("Burst"), Tooltip("Many particles in one moment")) FParticleBurstModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, Tooltip("How many appear"))
    FParticleNumber Count = 20.0f;

    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("s"), Tooltip("How long after the start of the emitter"))
    float At = 0.0f;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Appear; }
    [[nodiscard]] FParticleBirths Appear(const FParticleMoment& Moment) const override;
};

// Particles along the way that the effect moves
struct MSTRUCT(DisplayName("Over Distance"), Tooltip("Particles along the way while the effect moves, such as dust behind a wheel"))
FParticleDistanceModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, DisplayName("Each Meter"), Tooltip("How many appear for each meter that the effect moves"))
    FParticleNumber PerMeter = 5.0f;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Appear; }
    [[nodiscard]] FParticleBirths Appear(const FParticleMoment& Moment) const override;
};

// Particles appear where something happens to those of another emitter
struct MSTRUCT(DisplayName("After Another"), Tooltip("Particles appear where those of another emitter hit something, go or fly, such as the splash of a drop or the trail of a spark"))
FParticleAfterModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, Tooltip("The emitter of this effect whose particles it waits for"))
    FString Emitter;

    MPROPERTY(EditAnywhere, Tooltip("What has to happen to one of them: it appears, hits something, goes, or simply lives, for a trail"))
    EParticleEvent When = EParticleEvent::Goes;

    MPROPERTY(EditAnywhere, Tooltip("How many appear each time. With Lives, how many in each second for each of them"))
    FParticleNumber Count = 5.0f;

    MPROPERTY(EditAnywhere, DisplayName("Keep Speed"), ClampMin(-1.0f), ClampMax(1.0f), Tooltip("How much of its speed they get besides their own"))
    float Speed = 0.0f;

    MPROPERTY(EditAnywhere, DisplayName("Take Color"), Tooltip("They have its color besides their own"))
    bool bColor = false;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Appear; }
    [[nodiscard]] FParticleSource GetSource() const override;
};

// Particles appear in a ball
struct MSTRUCT(DisplayName("Ball"), Tooltip("Particles appear in a ball, or in a disc in a 2D scene")) FParticleBallModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Radius = 50.0f;

    MPROPERTY(EditAnywhere, DisplayName("Only on Its Skin"), Tooltip("None appear inside of it"))
    bool bSkin = false;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Shape; }
    void Start(FParticleRange& New) const override;
};

// Particles appear in a box
struct MSTRUCT(DisplayName("Box"), Tooltip("Particles appear in a box, such as rain below a cloud")) FParticleBoxModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    FVector Size = FVector(100.0f, 100.0f, 100.0f);

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Shape; }
    void Start(FParticleRange& New) const override;
};

// Particles appear on a ring
struct MSTRUCT(DisplayName("Ring"), Tooltip("Particles appear on a ring that lies flat, such as the dust of a landing")) FParticleRingModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Radius = 50.0f;

    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("How wide its band is"))
    float Width = 0.0f;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Shape; }
    void Start(FParticleRange& New) const override;
};

// How long particles live
struct MSTRUCT(DisplayName("Life"), Tooltip("How long each particle lives")) FParticleLifeModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, Units("s"))
    FParticleNumber Seconds = FParticleNumber(1.0f, 2.0f);

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Start; }
    void Start(FParticleRange& New) const override;
};

// Which way particles go at first
enum class EParticleWay : uint8
{
    Direction, // One way, and a bit aside
    Outward,   // Away from the middle of the effect
};

// How fast particles go at first, and which way
struct MSTRUCT(DisplayName("Speed"), Tooltip("How fast each particle goes at first, and which way")) FParticleSpeedModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, Units("cm/s"))
    FParticleNumber Speed = FParticleNumber(100.0f, 200.0f);

    MPROPERTY(EditAnywhere)
    EParticleWay Way = EParticleWay::Direction;

    MPROPERTY(EditAnywhere, EditCondition("Way == Direction"), Tooltip("0, 0, 1 is up. In a 2D scene Y is right and Z is up"))
    FVector Direction = FVector(0.0f, 0.0f, 1.0f);

    MPROPERTY(EditAnywhere, EditCondition("Way == Direction"), ClampMin(0.0f), ClampMax(180.0f), Units("\xC2\xB0"),
        Tooltip("How far aside of the direction it can go: 180 is any way"))
    float Spread = 20.0f;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Start; }
    void Start(FParticleRange& New) const override;
};

// How large particles are at first
struct MSTRUCT(DisplayName("Size"), Tooltip("How large each particle is at first")) FParticleSizeModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, Units("cm"))
    FParticleNumber Size = 10.0f;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Start; }
    void Start(FParticleRange& New) const override;
};

// The color of particles at first
struct MSTRUCT(DisplayName("Color"), Tooltip("The color of each particle: one between two")) FParticleColorModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere)
    FColor From = FColor::White();

    MPROPERTY(EditAnywhere)
    FColor To = FColor::White();

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Start; }
    void Start(FParticleRange& New) const override;
};

// How particles are turned and how they spin
struct MSTRUCT(DisplayName("Turn"), Tooltip("How each particle is turned at first, and how fast it spins")) FParticleTurnModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, Units("\xC2\xB0"))
    FParticleNumber Angle = FParticleNumber(0.0f, 360.0f);

    MPROPERTY(EditAnywhere, Units("\xC2\xB0/s"), Tooltip("Degrees each second. Less than 0 spins the other way"))
    FParticleNumber Spin = 0.0f;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Start; }
    void Start(FParticleRange& New) const override;
};

// Particles fall
struct MSTRUCT(DisplayName("Gravity"), Tooltip("Lets particles fall")) FParticleGravityModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, Tooltip("1 falls as a stone does, 0.1 as a feather. Less than 0 rises, as hot smoke does"))
    float Share = 1.0f;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Forces; }
    void Move(FParticleRange& Range) const override;
};

// The wind of the scene takes particles along
struct MSTRUCT(DisplayName("Wind"), Tooltip("The Wind of the scene takes particles along")) FParticleWindModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, Tooltip("How much of the wind they feel: 1 is all of it"))
    float Share = 1.0f;

    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("How fast they go along with it: 1 takes about a second, 10 is almost at once"))
    float Grip = 1.0f;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Forces; }
    void Move(FParticleRange& Range) const override;
};

// The air slows particles down
struct MSTRUCT(DisplayName("Drag"), Tooltip("The air slows particles down")) FParticleDragModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("How much: with 1, a third of the speed is left after a second"))
    float Strength = 1.0f;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Forces; }
    void Move(FParticleRange& Range) const override;
};

// Particles swirl as in restless air
struct MSTRUCT(DisplayName("Turbulence"), Tooltip("Particles swirl as in restless air")) FParticleTurbulenceModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, Units("cm/s"), Tooltip("How much speed the swirls give in each second"))
    float Strength = 100.0f;

    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How large the swirls are"))
    float Size = 200.0f;

    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("How fast the swirls themselves change"))
    float Pace = 0.5f;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Forces; }
    void Move(FParticleRange& Range) const override;
};

// Particles are pulled to a point
struct MSTRUCT(DisplayName("Pull"), Tooltip("Pulls particles to a point, or pushes them away")) FParticlePullModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("The point, seen from the middle of the effect"))
    FVector Point;

    MPROPERTY(EditAnywhere, Units("cm/s"), Tooltip("How much speed it gives in each second. Less than 0 pushes away"))
    float Strength = 200.0f;

    MPROPERTY(EditAnywhere, Units("cm/s"), Tooltip("How much speed around the point it gives in each second, as in a whirl"))
    float Swirl = 0.0f;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Forces; }
    void Move(FParticleRange& Range) const override;
};

// Particles bounce on the ground
struct MSTRUCT(DisplayName("Ground"), Tooltip("Particles bounce on a flat ground below the effect, such as sparks and stones")) FParticleGroundModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("How high the ground is, seen from the middle of the effect. Less than 0 is below it"))
    float Height = 0.0f;

    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How much of its speed a particle keeps when it bounces: 0 lies down, 1 bounces forever"))
    float Bounce = 0.4f;

    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How much the ground slows it along the way at each bounce"))
    float Friction = 0.2f;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Hits; }
    void Move(FParticleRange& Range) const override;
};

// Particles bounce off the colliders of the scene
struct MSTRUCT(DisplayName("Collide"), Tooltip("Particles bounce off what has a collider, such as floors, walls and people")) FParticleCollideModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How much of its speed a particle keeps when it bounces: 0 stays there, 1 bounces forever"))
    float Bounce = 0.4f;

    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How much a surface holds on to it: 0 slides as on ice, and with 1 it also stays on a slope"))
    float Friction = 0.5f;

    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How much of a particle stays above the ground: with 0 its middle touches, with 1 its edge"))
    float Radius = 0.5f;

    MPROPERTY(EditAnywhere, DisplayName("Goes"), Tooltip("It is gone once it hits something, such as a drop of rain"))
    bool bGoes = false;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::Hits; }
    void Move(FParticleRange& Range) const override;

private: // Functions
    /** Lets the particle at Index bounce off or lie down where Hit is, with Passed seconds of the step left */
    void Meet(FParticleRange& Range, int32 Index, const struct FParticleHit& Hit, float Passed) const;
};

// The size of particles changes
struct MSTRUCT(DisplayName("Size over Life"), Tooltip("How large a particle is from when it appears until it goes")) FParticleSizeOverLifeModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, Tooltip("Times its size at first, from when it appears until it goes"))
    FCurve Size = FCurve::MakeLine(0.0f, 1.0f, 1.0f, 0.0f);

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::OverLife; }
    void Show(FParticleRange& Range) const override;
};

// The color of particles changes
struct MSTRUCT(DisplayName("Color over Life"), Tooltip("The color of a particle from when it appears until it goes")) FParticleColorOverLifeModule final : public FParticleModule
{
    /** White that fades away */
    FParticleColorOverLifeModule();

    MPROPERTY(EditAnywhere, Tooltip("Times its color at first, from when it appears until it goes"))
    FParticleGradient Colors;

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::OverLife; }
    void Show(FParticleRange& Range) const override;
};

// The speed of particles changes
struct MSTRUCT(DisplayName("Speed over Life"), Tooltip("How much of its speed a particle uses from when it appears until it goes")) FParticleSpeedOverLifeModule final : public FParticleModule
{
    MPROPERTY(EditAnywhere, Tooltip("Times its speed, from when it appears until it goes"))
    FCurve Speed = FCurve::MakeLine(0.0f, 1.0f, 1.0f, 0.0f);

    [[nodiscard]] EParticleGroup GetGroup() const override { return EParticleGroup::OverLife; }
    void Move(FParticleRange& Range) const override;
};
