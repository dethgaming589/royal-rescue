#include "RoyalHUD.h"
#include "RoyalBosses.h"
#include "RoyalArt.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
constexpr float FieldW = 600.f;
constexpr float FieldH = 700.f;
constexpr float Dot = 3.f; // one square of the pixel art
constexpr float ShipY = FieldH - 70.f;
constexpr int32 LifeEvery = 55;
constexpr int32 BeamTime = 8;
const TCHAR* const Letters = TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ");
constexpr int32 LetterCount = 37;

// the guns and their numbers, as in the Python game (times are in frames, 60 to a second)
struct FGunType { const TCHAR* Name; int32 Delay; int32 Mag; int32 Reload; float Speed; int32 Reach; float Damage; float Spread; int32 Pellets; bool bAuto; int32 Burst; bool bPierce; float Blast; };
const FGunType Guns[] = {
    {TEXT("Laser"), 18, 0, 0, 0.f, 0, 1.f, 0.f, 1, true, 1, false, 0.f},
    {TEXT("Pistol"), 9, 12, 55, 17.f, 45, 1.f, 0.012f, 1, false, 1, false, 0.f},
    {TEXT("SMG"), 4, 30, 75, 15.f, 34, 0.4f, 0.09f, 1, true, 1, false, 0.f},
    {TEXT("Assault rifle"), 6, 30, 105, 20.f, 50, 0.6f, 0.02f, 1, true, 1, false, 0.f},
    {TEXT("Burst rifle"), 24, 24, 100, 21.f, 50, 0.7f, 0.012f, 1, false, 3, false, 0.f},
    {TEXT("Shotgun"), 42, 6, 26, 14.f, 26, 0.6f, 0.2f, 8, false, 1, false, 0.f},
    {TEXT("Sniper rifle"), 55, 5, 150, 34.f, 30, 5.f, 0.f, 1, false, 1, true, 0.f},
    {TEXT("Machine gun"), 14, 100, 260, 18.f, 48, 0.4f, 0.06f, 1, true, 1, false, 0.f},
    {TEXT("Rocket launcher"), 30, 1, 110, 3.f, 90, 6.f, 0.f, 1, false, 1, false, 85.f},
};
constexpr int32 GunCount = UE_ARRAY_COUNT(Guns);
constexpr int32 Shotgun = 5;
constexpr int32 MachineGun = 7;

static const char* const DroneArt[] = {
    ".d...........d.",
    "dmd...ggg...dmd",
    "dmmd.gmmmg.dmmd",
    "dllmmmlllmmmlld",
    ".dlmmwwmwwmmld.",
    "..dmmwkmkwmmd..",
    "...dmmmmmmmd...",
    "....dmmymmd....",
    ".....dmymd.....",
    "......dmd......",
    ".......d.......",
};

FColor Shade(const FColor& C, float K)
{
    auto Mix = [K](uint8 V) { return static_cast<uint8>(K <= 1.f ? V * K : V + (255 - V) * (K - 1.f)); };
    return FColor(Mix(C.R), Mix(C.G), Mix(C.B));
}

FString ScoresFile()
{
    return FPaths::ProjectSavedDir() + TEXT("royal_top_scores.txt");
}

/** Did the bullet pass within Radius of (X, Y) this frame? Fast bullets cannot skip over things. */
bool Passed(float ShotX, float ShotY, float SpeedX, float SpeedY, float X, float Y, float Radius)
{
    const float Along = FMath::Max(SpeedX * SpeedX + SpeedY * SpeedY, 1.f);
    const float Back = FMath::Clamp(((ShotX - X) * SpeedX + (ShotY - Y) * SpeedY) / Along, 0.f, 1.f);
    return FMath::Square(ShotX - SpeedX * Back - X) + FMath::Square(ShotY - SpeedY * Back - Y) < Radius * Radius;
}
}

void ARoyalHUD::BeginPlay()
{
    Super::BeginPlay();
    FString Answer;
    if (FFileHelper::LoadFileToString(Answer, *(FPaths::ProjectSavedDir() + TEXT("royal_adult.txt"))) && Answer == TEXT("yes"))
    {
        State = EState::Title;
    }
    Rescued = 0;
    TArray<FString> Lines;
    FFileHelper::LoadFileToStringArray(Lines, *ScoresFile());
    for (const FString& Line : Lines)
    {
        TArray<FString> Parts;
        Line.ParseIntoArray(Parts, TEXT("\t"), false);
        if (Parts.Num() == 2 && Ladder.Num() < 10)
        {
            Ladder.Add(FEntry{FCString::Atoi(*Parts[0]), Parts[1]});
        }
    }
}

void ARoyalHUD::SaveScores() const
{
    TArray<FString> Lines;
    for (const FEntry& Entry : Ladder)
    {
        Lines.Add(FString::Printf(TEXT("%d\t%s"), Entry.Score, *Entry.Name));
    }
    FFileHelper::SaveStringArrayToFile(Lines, *ScoresFile());
}

void ARoyalHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas)
    {
        return;
    }
    const float ScreenW = static_cast<float>(Canvas->SizeX);
    const float ScreenH = static_cast<float>(Canvas->SizeY);
    Zoom = FMath::Min(ScreenW / FieldW, ScreenH / FieldH);
    Left = (ScreenW - FieldW * Zoom) / 2.f;
    Top = (ScreenH - FieldH * Zoom) / 2.f;

    ReadControls();

    // the game counts in frames like the original, so run one step for each 60th of a second
    Waiting = FMath::Min(Waiting + GetWorld()->GetDeltaSeconds() * 60.f, 4.f);
    while (Waiting >= 1.f)
    {
        Waiting -= 1.f;
        Step();
        // a button press counts once, however many steps this picture covers
        Keys.bPressed = Keys.bStart = Keys.bReload = Keys.bEnter = Keys.bJump = Keys.bFire = false;
        Keys.Swap = Keys.Turn = Keys.Slot = Keys.Answer = 0;
    }

    DrawRect(FLinearColor::Black, 0.f, 0.f, ScreenW, ScreenH);
    DrawField();
}

void ARoyalHUD::ReadControls()
{
    APlayerController* Player = GetOwningPlayerController();
    if (!Player)
    {
        return;
    }
    auto Down = [Player](const FKey& A, const FKey& B) { return Player->IsInputKeyDown(A) || Player->IsInputKeyDown(B); };
    auto Hit = [Player](const FKey& A, const FKey& B) { return Player->WasInputKeyJustPressed(A) || Player->WasInputKeyJustPressed(B); };

    float Steer = 0.f;
    if (Down(EKeys::Left, EKeys::A) || Player->IsInputKeyDown(EKeys::Gamepad_DPad_Left))
    {
        Steer -= 1.f;
    }
    if (Down(EKeys::Right, EKeys::D) || Player->IsInputKeyDown(EKeys::Gamepad_DPad_Right))
    {
        Steer += 1.f;
    }
    const float Stick = Player->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
    if (FMath::Abs(Stick) > 0.25f)
    {
        Steer = Stick;
    }
    Keys.bHeld = Down(EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom);
    // presses are collected until a game step has used them
    Keys.bPressed |= Hit(EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom);
    Keys.bStart |= Hit(EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom) || Player->WasInputKeyJustPressed(EKeys::LeftMouseButton);
    Keys.bEnter |= Hit(EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom);
    Keys.bReload |= Hit(EKeys::R, EKeys::Gamepad_FaceButton_Left);
    if (Hit(EKeys::E, EKeys::Gamepad_RightShoulder)) { Keys.Swap = 1; }
    if (Hit(EKeys::Q, EKeys::Gamepad_LeftShoulder)) { Keys.Swap = -1; }
    if (Hit(EKeys::Up, EKeys::Gamepad_DPad_Up) || Player->WasInputKeyJustPressed(EKeys::W)) { Keys.Turn = 1; }
    if (Hit(EKeys::Down, EKeys::Gamepad_DPad_Down) || Player->WasInputKeyJustPressed(EKeys::S)) { Keys.Turn = -1; }
    if (Hit(EKeys::Right, EKeys::Gamepad_DPad_Right)) { Keys.Slot = 1; }
    if (Hit(EKeys::Left, EKeys::Gamepad_DPad_Left)) { Keys.Slot = -1; }

    // on a touch screen: the ship follows your finger and keeps firing; tap the gun's name to change guns
    float FingerX = 0.f;
    float FingerY = 0.f;
    bool bTouching = false;
    Player->GetInputTouchState(ETouchIndex::Touch1, FingerX, FingerY, bTouching);
    if (bTouching && State != EState::Cavern)
    {
        TouchX = (FingerX - Left) / Zoom;
        TouchY = (FingerY - Top) / Zoom;
        const bool bNew = !bWasTouching;
        if (State == EState::Age)
        {
            // a phone has no mouse, so the two answers take a tap as well
            if (bNew && TouchY > 415.f && TouchY < 490.f) { Keys.Answer = 1; }
            else if (bNew && TouchY > 500.f && TouchY < 575.f) { Keys.Answer = 2; }
        }
        else if (State == EState::Initials)
        {
            if (bNew && TouchY > 500.f)
            {
                Keys.bEnter = true;
            }
            else if (bNew)
            {
                Slot = FMath::Clamp(static_cast<int32>((TouchX - 150.f) / 100.f), 0, 2);
                Keys.Turn = TouchY < 340.f ? 1 : -1;
            }
        }
        else if (State == EState::Playing && TouchY < 90.f)
        {
            Keys.Swap = bNew ? 1 : Keys.Swap;
        }
        else
        {
            Steer = FMath::Clamp((TouchX - ShipX) / 40.f, -1.f, 1.f);
            Keys.bHeld = true;
            Keys.bPressed |= !Guns[Gun].bAuto || bNew; // single-shot guns keep firing under a finger
            Keys.bStart |= bNew;
        }
    }
    bWasTouching = bTouching;
    Keys.bJump |= Hit(EKeys::J, EKeys::W) || Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
    Keys.bFire |= Player->WasInputKeyJustPressed(EKeys::SpaceBar) || Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left);
    if (Hit(EKeys::One, EKeys::Y)) { Keys.Answer = 1; }
    if (Hit(EKeys::Two, EKeys::N)) { Keys.Answer = 2; }
    if (State == EState::Age && Player->WasInputKeyJustPressed(EKeys::LeftMouseButton))
    {
        float MouseX = 0.f;
        float MouseY = 0.f;
        if (Player->GetMousePosition(MouseX, MouseY))
        {
            const float Y = (MouseY - Top) / Zoom;
            Keys.Answer = Y > 400.f && Y < 480.f ? 1 : Y > 490.f && Y < 570.f ? 2 : 0;
        }
    }
    if (State == EState::Cavern)
    {
        // in the cavern, fingers work the buttons along the bottom: left, right, jump, fire
        const ETouchIndex::Type Fingers[] = {ETouchIndex::Touch1, ETouchIndex::Touch2, ETouchIndex::Touch3};
        static bool bHadJump = false;
        static bool bHadFire = false;
        bool bJumpNow = false;
        bool bFireNow = false;
        for (const ETouchIndex::Type Finger : Fingers)
        {
            float X = 0.f;
            float Y = 0.f;
            bool bOn = false;
            Player->GetInputTouchState(Finger, X, Y, bOn);
            if (bOn && (Y - Top) / Zoom > 640.f)
            {
                const float At = (X - Left) / Zoom;
                if (At < 150.f) { Steer = -1.f; }
                else if (At < 300.f) { Steer = 1.f; }
                else if (At < 450.f) { bJumpNow = true; }
                else { bFireNow = true; }
            }
        }
        Keys.bJump |= bJumpNow && !bHadJump;
        Keys.bFire |= bFireNow && !bHadFire;
        bHadJump = bJumpNow;
        bHadFire = bFireNow;
    }
    Keys.Steer = Steer;
}

void ARoyalHUD::StartGame()
{
    State = EState::Playing;
    Score = 0;
    Lives = 0;
    NextLife = LifeEvery;
    NextBoss = 3;
    Safe = 0;
    ShipX = FieldW / 2.f;
    Velocity = 0.f;
    Boss = FBoss();
    Place = -1;
    bBeacon = false;
    BeaconWait = 1500;
    Shots.Reset();
    Blasts.Reset();
    Sparks.Reset();
    Drones.Reset();
    for (int32 Index = 0; Index < 5; ++Index)
    {
        Drones.Add(NewDrone());
    }
    FitGun(Gun);
    Delay = 20;
}

ARoyalHUD::FDrone ARoyalHUD::NewDrone() const
{
    const float Drift = static_cast<float>(FMath::RandRange(1, 2)) * (FMath::RandBool() ? 1.f : -1.f);
    return FDrone{FMath::FRandRange(30.f, FieldW - 30.f), FMath::FRandRange(-300.f, -30.f), Drift};
}

void ARoyalHUD::Step()
{
    ++Ticks;
    if (Hold > 0)
    {
        --Hold;
        Keys.bStart = Keys.bEnter = false;
    }
    for (FSpark& Spark : Sparks)
    {
        Spark.X += Spark.SpeedX;
        Spark.Y += Spark.SpeedY;
        --Spark.Life;
    }
    Sparks.RemoveAll([](const FSpark& Spark) { return Spark.Life <= 0; });
    for (FBlast& Blast : Blasts)
    {
        --Blast.Left;
    }
    Blasts.RemoveAll([](const FBlast& Blast) { return Blast.Left <= 0; });

    if (State == EState::Age)
    {
        if (Keys.Answer == 1) { SayYes(); }
        else if (Keys.Answer == 2 && GetOwningPlayerController())
        {
            GetOwningPlayerController()->ConsoleCommand(TEXT("quit"));
        }
    }
    else if (State == EState::Cavern)
    {
        PlayCavern();
    }
    else if (State == EState::Rescue)
    {
        PlayRescue();
    }
    else if (State == EState::Playing)
    {
        Play();
    }
    else if (State == EState::Initials)
    {
        EditInitials();
    }
    else if (Keys.bStart)
    {
        StartGame();
    }
}

void ARoyalHUD::Play()
{
    // the ship: the "Balanced" engine
    Velocity = (Velocity + Keys.Steer * 3.2f) * 0.7f;
    ShipX += Velocity;
    if (ShipX < 25.f || ShipX > FieldW - 25.f)
    {
        ShipX = FMath::Clamp(ShipX, 25.f, FieldW - 25.f);
        Velocity *= -0.6f;
    }
    Safe = FMath::Max(Safe - 1, 0);
    Shoot();

    // a landing beacon appears now and then: fly into it to go down
    if (bBeacon)
    {
        BeaconY += 0.6f;
        if (FMath::Abs(BeaconX - ShipX) < 40.f && BeaconY > ShipY - 30.f)
        {
            StartCavern();
            return;
        }
        if (BeaconY > FieldH)
        {
            bBeacon = false;
            BeaconWait = 2400;
        }
    }
    else if (!Boss.bHere && --BeaconWait <= 0)
    {
        bBeacon = true;
        BeaconX = FMath::FRandRange(100.f, FieldW - 100.f);
        BeaconY = -40.f;
    }

    const int32 Level = Score / 10 + 1;
    if (!Boss.bHere && Score >= (NextBoss - 1) * 10 + 5)
    {
        Boss = FBoss();
        Boss.bHere = true;
        Boss.Full = Boss.Health = static_cast<float>(5 + FMath::Min(Level, 45));
        Boss.Art = FMath::Max(Level / 3 - 1, 0) % static_cast<int32>(UE_ARRAY_COUNT(BossArt));
    }

    // bullets fly; rockets speed up and go off at the end of their flight
    for (int32 Index = Shots.Num() - 1; Index >= 0; --Index)
    {
        FShot& Shot = Shots[Index];
        if (Shot.Blast > 0.f)
        {
            const float Pace = FMath::Max(FMath::Sqrt(Shot.SpeedX * Shot.SpeedX + Shot.SpeedY * Shot.SpeedY), 1.f);
            const float Gain = FMath::Min(17.f, Pace + 0.5f) / Pace;
            Shot.SpeedX *= Gain;
            Shot.SpeedY *= Gain;
        }
        Shot.X += Shot.SpeedX;
        Shot.Y += Shot.SpeedY;

        bool bGone = false;
        if (Boss.bHere && Passed(Shot.X, Shot.Y, Shot.SpeedX, Shot.SpeedY, Boss.X, Boss.Y, 62.f + Shot.Blast / 4.f))
        {
            Boss.Health -= Shot.Damage;
            Sparkle(Shot.X, Shot.Y, 4);
            bGone = true;
        }
        else if (!Boss.bHere)
        {
            for (int32 Drone = 0; Drone < Drones.Num(); ++Drone)
            {
                if (Drones[Drone].Y > 0.f && Passed(Shot.X, Shot.Y, Shot.SpeedX, Shot.SpeedY, Drones[Drone].X, Drones[Drone].Y, 24.f))
                {
                    Destroy(Drone);
                    bGone = !Shot.bPierce;
                    if (bGone || Shot.Blast > 0.f) { break; }
                }
            }
        }
        if (bGone || --Shot.Life <= 0)
        {
            const float X = Shot.X;
            const float Y = Shot.Y;
            const float Blast = Shot.Blast;
            Shots.RemoveAt(Index);
            if (Blast > 0.f)
            {
                Explode(X, Y);
            }
        }
    }

    if (Boss.bHere)
    {
        MoveBoss();
        if (Boss.Y > FieldH - 110.f)
        {
            Die();
        }
        if (Boss.Health <= 0.f)
        {
            Sparkle(Boss.X, Boss.Y, 60);
            Boss.bHere = false;
            Score = FMath::Max(Score + 5, NextBoss * 10); // on to the next level
            NextBoss = ((Score / 10 + 1) + 2) / 3 * 3;
        }
    }
    else
    {
        const float Speed = FMath::Min(2.2f, 0.25f + (Level - 1) * 0.1f);
        for (FDrone& Drone : Drones)
        {
            Drone.X += Drone.Drift * 0.4f;
            Drone.Y += Speed + FMath::Sin(Ticks / 12.f + Drone.Drift) * 0.1f;
            if (Drone.X < 20.f || Drone.X > FieldW - 20.f)
            {
                Drone.Drift *= -1.f;
                Drone.X = FMath::Clamp(Drone.X, 20.f, FieldW - 20.f);
            }
            if (Drone.Y > FieldH - 60.f)
            {
                Die();
                break;
            }
        }
    }

    while (Score >= NextLife)
    {
        ++Lives;
        NextLife += LifeEvery;
    }
}

void ARoyalHUD::Destroy(int32 Index)
{
    Sparkle(Drones[Index].X, Drones[Index].Y, 12);
    Drones[Index] = NewDrone();
    ++Score;
}

void ARoyalHUD::Sparkle(float X, float Y, int32 Count)
{
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Sparks.Add(FSpark{X, Y, FMath::FRandRange(-3.f, 3.f), FMath::FRandRange(-3.f, 3.f), FMath::RandRange(12, 28)});
    }
}

void ARoyalHUD::Explode(float X, float Y)
{
    Blasts.Add(FBlast{X, Y, 14});
    if (!Boss.bHere)
    {
        for (int32 Index = 0; Index < Drones.Num(); ++Index)
        {
            if (Drones[Index].Y > 0.f && FMath::Square(Drones[Index].X - X) + FMath::Square(Drones[Index].Y - Y) < 85.f * 85.f)
            {
                Destroy(Index);
            }
        }
    }
}

void ARoyalHUD::FitGun(int32 Number)
{
    Gun = Number;
    Ammo = Guns[Gun].Mag;
    Delay = Loading = Queued = Beam = 0;
    Heat = 0.f;
}

void ARoyalHUD::Reload()
{
    if (Guns[Gun].Mag > 0 && Loading == 0 && Ammo < Guns[Gun].Mag)
    {
        Loading = Guns[Gun].Reload;
        Queued = 0;
    }
}

void ARoyalHUD::Shoot()
{
    if (Keys.Swap != 0)
    {
        FitGun((Gun + Keys.Swap + GunCount) % GunCount);
    }
    const FGunType& Type = Guns[Gun];
    Delay = FMath::Max(Delay - 1, 0);
    Beam = FMath::Max(Beam - 1, 0);
    if (!Keys.bHeld)
    {
        Heat = FMath::Max(Heat - 0.35f, 0.f); // recoil settles, the machine gun winds down
    }
    if (Keys.bReload)
    {
        Reload();
    }
    if (Loading > 0)
    {
        if (--Loading == 0)
        {
            if (Gun == Shotgun) // shells go in one at a time
            {
                if (++Ammo < Type.Mag) { Loading = Type.Reload; }
            }
            else
            {
                Ammo = Type.Mag;
            }
        }
        if (Keys.bPressed && Gun == Shotgun && Ammo > 0)
        {
            Loading = 0; // stop loading and shoot
        }
    }

    const bool bTrigger = Type.bAuto ? Keys.bHeld : Keys.bPressed;
    const bool bBurst = Queued > 0 && Delay == 0;
    if (!bBurst && !(bTrigger && Delay == 0 && Loading == 0))
    {
        return;
    }
    if (Type.Mag > 0 && Ammo == 0)
    {
        Queued = 0;
        Reload();
        return;
    }
    Queued = bBurst ? Queued - 1 : Type.Burst - 1;
    if (Type.Mag > 0)
    {
        --Ammo;
    }

    int32 Wait = Type.Delay;
    float Spread = Type.Spread;
    if (Gun == MachineGun) // starts slow, then winds up
    {
        Wait = FMath::Max(4, Wait - static_cast<int32>(Heat));
    }
    else if (Type.bAuto) // the longer you hold it, the more it climbs
    {
        Spread *= 1.f + FMath::Min(Heat, 12.f) / 4.f;
    }
    Heat += 1.f;
    Delay = Queued > 0 ? 3 : FMath::Max(Wait, 2);

    if (Gun == 0) // the laser hits everything in its path at once
    {
        Beam = BeamTime;
        BeamX = ShipX;
        if (Boss.bHere)
        {
            if (FMath::Abs(Boss.X - ShipX) < 65.f) { Boss.Health -= 1.f; }
        }
        else
        {
            for (int32 Index = 0; Index < Drones.Num(); ++Index)
            {
                if (Drones[Index].Y > 0.f && FMath::Abs(Drones[Index].X - ShipX) < 22.f) { Destroy(Index); }
            }
        }
    }
    else
    {
        for (int32 Pellet = 0; Pellet < Type.Pellets; ++Pellet)
        {
            const float Angle = -UE_PI / 2.f + FMath::FRandRange(-Spread, Spread);
            AddShot(Angle, Type.Speed * (Type.Pellets > 1 ? FMath::FRandRange(0.85f, 1.1f) : 1.f));
        }
    }
    if (Type.Mag > 0 && Ammo == 0)
    {
        Reload();
    }
}

void ARoyalHUD::AddShot(float Angle, float Speed)
{
    const FGunType& Type = Guns[Gun];
    Shots.Add(FShot{ShipX, ShipY, FMath::Cos(Angle) * Speed, FMath::Sin(Angle) * Speed, Type.Reach, Type.Damage, Type.bPierce, Type.Blast});
}

void ARoyalHUD::MoveBoss()
{
    ++Boss.Age;
    Boss.Y += Boss.Y < 130.f ? 1.5f : 0.15f;
    switch (BossArt[Boss.Art].Move)
    {
    case 0: // weave
        Boss.X += Boss.Side;
        break;
    case 1: // zigzag
        Boss.X += Boss.Side * 2.2f;
        if (Boss.Age % 70 == 0) { Boss.Side *= -1.f; }
        break;
    case 2: // swoop
        Boss.X += Boss.Side * 1.3f;
        if (Boss.Y > 110.f) { Boss.Y += FMath::Sin(Boss.Age / 28.f) * 1.4f; }
        break;
    case 3: // hunt
        Boss.X += FMath::Clamp(ShipX - Boss.X, -1.1f, 1.1f);
        break;
    default: // blink
        if (Boss.Age % 150 == 0) { Boss.X = FMath::FRandRange(100.f, FieldW - 100.f); }
        break;
    }
    if (Boss.X < 80.f || Boss.X > FieldW - 80.f)
    {
        Boss.X = FMath::Clamp(Boss.X, 80.f, FieldW - 80.f);
        Boss.Side *= -1.f;
    }
}

void ARoyalHUD::Die()
{
    if (Safe > 0)
    {
        return;
    }
    Sparkle(ShipX, ShipY, 40);
    if (Lives <= 0)
    {
        EndRun();
        return;
    }
    --Lives;
    Safe = 60;
    for (FDrone& Drone : Drones)
    {
        Drone = NewDrone();
    }
    if (Boss.bHere)
    {
        Boss.Y = 130.f;
    }
}

void ARoyalHUD::EndRun()
{
    Hold = 45;
    Place = 0;
    while (Place < Ladder.Num() && Ladder[Place].Score >= Score)
    {
        ++Place;
    }
    if (Score <= 0 || Place >= 10)
    {
        Place = -1;
        State = EState::Over;
        return;
    }
    Slot = 0;
    State = EState::Initials;
}

void ARoyalHUD::EditInitials()
{
    Slot = FMath::Clamp(Slot + Keys.Slot, 0, 2);
    if (Keys.Turn != 0)
    {
        int32 At = 0;
        while (At < LetterCount - 1 && Letters[At] != Initials[Slot])
        {
            ++At;
        }
        Initials[Slot] = Letters[(At + Keys.Turn + LetterCount) % LetterCount];
    }
    if (Keys.bEnter)
    {
        Ladder.Insert(FEntry{Score, Initials}, Place);
        if (Ladder.Num() > 10)
        {
            Ladder.SetNum(10);
        }
        SaveScores();
        State = EState::Over;
    }
}

void ARoyalHUD::Box(float X, float Y, float W, float H, const FColor& Color)
{
    // cut off whatever is outside the field, so nothing shows in the side borders
    const float X2 = FMath::Min(X + W, FieldW);
    const float Y2 = FMath::Min(Y + H, FieldH);
    X = FMath::Max(X, 0.f);
    Y = FMath::Max(Y, 0.f);
    if (X2 > X && Y2 > Y)
    {
        DrawRect(FLinearColor(Color), Left + X * Zoom, Top + Y * Zoom, (X2 - X) * Zoom, (Y2 - Y) * Zoom);
    }
}

void ARoyalHUD::Sprite(const char* const* Rows, int32 Count, float CenterX, float CenterY, const FColor& Main, const FColor& Dark)
{
    const int32 Columns = FCStringAnsi::Strlen(Rows[0]);
    const float StartX = CenterX - Columns * Dot / 2.f;
    const float StartY = CenterY - Count * Dot / 2.f;
    for (int32 Row = 0; Row < Count; ++Row)
    {
        int32 Column = 0;
        while (Column < Columns)
        {
            const char Letter = Rows[Row][Column];
            int32 End = Column + 1; // draw a run of the same color in one go
            while (End < Columns && Rows[Row][End] == Letter)
            {
                ++End;
            }
            FColor Color;
            bool bPaint = true;
            switch (Letter)
            {
            case 'm':
            case 'a': Color = Main; break;
            case 'b': Color = Dark; break;
            case 'd': Color = Shade(Dark, 0.62f); break;
            case 'l': Color = Shade(Main, 1.55f); break;
            case 'v': Color = FColor(90, 225, 255); break;
            case 'w': Color = FColor(255, 255, 255); break;
            case 'k': Color = FColor(52, 36, 70); break;
            case 'g': Color = FColor(170, 176, 196); break;
            case 'r': Color = FColor(235, 64, 80); break;
            case 'y': Color = FColor(255, 220, 90); break;
            default: bPaint = false; break;
            }
            if (bPaint)
            {
                Box(StartX + Column * Dot, StartY + Row * Dot, (End - Column) * Dot, Dot, Color);
            }
            Column = End;
        }
    }
}

void ARoyalHUD::Words(const FString& Text, float CenterX, float Y, const FColor& Color, float Size)
{
    UFont* Font = GEngine->GetLargeFont();
    float Width = 0.f;
    float Height = 0.f;
    GetTextSize(Text, Width, Height, Font, Size * Zoom);
    DrawText(Text, FLinearColor(Color), Left + CenterX * Zoom - Width / 2.f, Top + Y * Zoom, Font, Size * Zoom);
}

void ARoyalHUD::DrawScores(float Y)
{
    if (Ladder.Num() == 0)
    {
        return;
    }
    Words(TEXT("TOP SCORES"), 300.f, Y, FColor(80, 205, 255), 1.3f);
    for (int32 Index = 0; Index < FMath::Min(Ladder.Num(), 5); ++Index)
    {
        Words(FString::Printf(TEXT("%d.  %s   %d"), Index + 1, *Ladder[Index].Name, Ladder[Index].Score),
              300.f, Y + 30.f + Index * 24.f, Index == Place ? FColor(255, 196, 70) : FColor(255, 255, 255), 1.1f);
    }
}

void ARoyalHUD::DrawField()
{
    const FColor Gold(255, 190, 60);
    Box(0.f, 0.f, FieldW, FieldH, FColor(16, 8, 32));
    for (int32 Index = 0; Index < 90; ++Index)
    {
        const float Drop = (20.f + (Index % 4) * 18.f) / 60.f;
        const float Y = FMath::Fmod(Index * 137.f + Ticks * Drop, FieldH);
        Box(FMath::Fmod(Index * 71.f, FieldW - Dot), Y, Dot, Dot, FColor(150, 140, 200));
    }

    if (State == EState::Age)
    {
        DrawAge();
        return;
    }
    if (State == EState::Cavern)
    {
        DrawCavern();
        return;
    }
    if (State == EState::Rescue)
    {
        DrawRescue();
        return;
    }

    if (State == EState::Title)
    {
        Words(TEXT("VOID"), 300.f, 80.f, FColor(80, 235, 110), 5.f);
        Words(TEXT("SQUADRON"), 300.f, 170.f, FColor(80, 235, 110), 3.5f);
        Words(TEXT("ROYAL RESCUE   18+"), 300.f, 232.f, FColor(255, 196, 70), 1.4f);
        Words(TEXT("Made by DethDatGamer A.K.A Jarron Person"), 300.f, 260.f, FColor(255, 80, 170), 1.2f);
        Words(TEXT("Press Enter or tap to start"), 300.f, 310.f, FColor(255, 255, 255), 1.3f);
        Words(TEXT("Arrows or A/D move, Space fires"), 300.f, 345.f, FColor(190, 140, 255), 1.1f);
        Words(TEXT("Q and E change guns, R reloads"), 300.f, 370.f, FColor(190, 140, 255), 1.1f);
        DrawScores(420.f);
        Sprite(ShipArtRows, ShipArtCount, 300.f, 620.f, Gold, Gold);
        return;
    }

    if (State == EState::Initials)
    {
        Words(TEXT("NEW HIGH SCORE"), 300.f, 120.f, FColor(255, 196, 70), 2.5f);
        Words(FString::Printf(TEXT("Score %d  -  put your initials"), Score), 300.f, 190.f, FColor(255, 255, 255), 1.3f);
        for (int32 Index = 0; Index < 3; ++Index)
        {
            const float X = 200.f + Index * 100.f;
            const FColor Color = Index == Slot ? FColor(80, 235, 110) : FColor(255, 255, 255);
            Words(TEXT("+"), X, 250.f, Color, 2.f);
            Words(FString::Chr(Initials[Index]), X, 310.f, Color, 4.f);
            Words(TEXT("-"), X, 400.f, Color, 2.f);
            Box(X - 30.f, 385.f, 60.f, 5.f, Color);
        }
        Words(TEXT("Up/Down letter, Left/Right place"), 300.f, 470.f, FColor(190, 140, 255), 1.1f);
        Words(TEXT("Enter or tap here when done"), 300.f, 540.f, FColor(255, 255, 255), 1.3f);
        return;
    }

    if (Beam > 0)
    {
        Box(BeamX - 3.f, 0.f, 6.f, ShipY - 20.f, FColor(255, 40, 90));
    }
    for (const FShot& Shot : Shots)
    {
        if (Shot.Blast > 0.f)
        {
            Box(Shot.X - 4.f, Shot.Y - 9.f, 9.f, 18.f, FColor(255, 140, 50));
        }
        else
        {
            Box(Shot.X - 2.f, Shot.Y - 6.f, 4.f, 12.f, FColor(255, 220, 90));
        }
    }
    if (Boss.bHere)
    {
        const FBossArt& Art = BossArt[Boss.Art];
        Sprite(Art.Rows, Art.Count, Boss.X, Boss.Y, Art.Main, Art.Dark);
        Box(160.f, 48.f, 280.f, 12.f, FColor(80, 30, 30));
        Box(160.f, 48.f, 280.f * FMath::Max(Boss.Health, 0.f) / Boss.Full, 12.f, FColor(255, 70, 90));
        Words(Art.Name, 300.f, 64.f, Art.Main, 1.1f);
    }
    else
    {
        const FColor Red(232, 74, 100);
        for (const FDrone& Drone : Drones)
        {
            Sprite(DroneArt, UE_ARRAY_COUNT(DroneArt), Drone.X, Drone.Y, Red, Red);
        }
    }
    for (const FBlast& Blast : Blasts)
    {
        const float Reach = 20.f + (14 - Blast.Left) * 5.f;
        for (int32 Index = 0; Index < 16; ++Index)
        {
            const float Angle = Index * UE_PI / 8.f;
            Box(Blast.X + FMath::Cos(Angle) * Reach, Blast.Y + FMath::Sin(Angle) * Reach, 8.f, 8.f, FColor(255, 140, 50));
        }
    }
    if (bBeacon)
    {
        const float Pulse = 26.f + FMath::Sin(Ticks / 8.f) * 5.f;
        Box(BeaconX - Pulse, BeaconY - 3.f, Pulse * 2.f, 6.f, FColor(80, 235, 110));
        Box(BeaconX - 3.f, BeaconY - Pulse, 6.f, Pulse * 2.f, FColor(80, 235, 110));
        Words(TEXT("LAND HERE"), BeaconX, BeaconY + 30.f, FColor(80, 235, 110), 1.f);
    }
    for (const FSpark& Spark : Sparks)
    {
        Box(Spark.X, Spark.Y, Dot, Dot, FColor(255, 196, 70));
    }
    if (State == EState::Playing && Safe / 6 % 2 == 0)
    {
        Sprite(ShipArtRows, ShipArtCount, ShipX, ShipY + 20.f, Gold, Gold);
    }

    Words(FString::Printf(TEXT("Score %d    Level %d    Lives %d"), Score, Score / 10 + 1, Lives),
          300.f, 6.f, FColor(255, 255, 255), 1.2f);
    FString Status = Guns[Gun].Name;
    if (Guns[Gun].Mag > 0)
    {
        Status += FString::Printf(TEXT("  %d/%d"), Ammo, Guns[Gun].Mag);
        if (Loading > 0)
        {
            Status += TEXT("  reloading");
        }
    }
    Words(Status, 300.f, 26.f, FColor(80, 205, 255), 1.1f);
    if (State == EState::Over)
    {
        Words(TEXT("GAME OVER"), 300.f, 200.f, FColor(255, 80, 170), 3.f);
        Words(TEXT("Press Enter or tap to play again"), 300.f, 290.f, FColor(255, 255, 255), 1.3f);
        DrawScores(360.f);
    }
}
