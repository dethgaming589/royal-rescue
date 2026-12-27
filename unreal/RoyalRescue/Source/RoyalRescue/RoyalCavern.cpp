// The cavern under a landing, the rescue, and the 18+ question.
#include "RoyalHUD.h"
#include "RoyalArt.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
constexpr float ViewW = 600.f;
constexpr float CaveLength = 3180.f;
constexpr float Arena = CaveLength - 780.f; // where the boss room starts
constexpr float Ground = 640.f;
constexpr int32 SceneEnd = 600; // 10 seconds

struct FSpan { float Left; float Top; float Width; };
const FSpan Ledges[] = {{330, 540, 170}, {790, 540, 170}, {980, 440, 170}, {1180, 350, 170}, {1520, 530, 170},
                        {1750, 430, 170}, {1960, 340, 170}, {2340, 540, 170}, {2530, 450, 170}};
const float Pits[] = {640.f, 1340.f, 2170.f}; // each is 90 wide
}

void ARoyalHUD::SayYes()
{
    FFileHelper::SaveStringToFile(TEXT("yes"), *(FPaths::ProjectSavedDir() + TEXT("royal_adult.txt")));
    State = EState::Title;
    Hold = 20;
}

void ARoyalHUD::StartCavern()
{
    State = EState::Cavern;
    bBeacon = false;
    BeaconWait = 2400;
    Shots.Reset();
    Bullets.Reset();
    Orbs.Reset();
    Sparks.Reset();
    Velocity = 0.f;
    HeroX = SafeX = 140.f;
    Feet = WardenFeet = Ground;
    Fall = WardenFall = 0.f;
    Facing = 1.f;
    WardenFacing = -1.f;
    WardenX = CaveLength - 120.f;
    WardenHealth = 14;
    bGrounded = true;
    bFighting = false;
    Grace = CaveTime = 0;
    Hearts = 3;
    HeroSafe = 60;
    Delay = 20;

    // each crawler: the ledge or floor it walks, from one end to the other
    const float Walks[][3] = {{Ground, 400, 600}, {Ground, 780, 1150}, {440, 980, 1150}, {Ground, 1480, 1900},
                              {340, 1960, 2130}, {Ground, 2320, 2600}, {Ground, 2650, 2850}};
    Crawlers.Reset();
    for (const auto& Walk : Walks)
    {
        Crawlers.Add(FCrawler{(Walk[1] + Walk[2]) / 2.f, Walk[0], Walk[1], Walk[2], FMath::RandBool() ? 1.f : -1.f});
    }
}

void ARoyalHUD::CavernHurt()
{
    --Hearts;
    HeroSafe = 75;
}

void ARoyalHUD::LeaveCavern(bool bRescued)
{
    if (bRescued)
    {
        ++Rescued;
        ++Lives;
    }
    State = EState::Playing;
    Safe = 120; // a moment to get your bearings back in space
    for (FDrone& Drone : Drones)
    {
        Drone = NewDrone();
    }
}

void ARoyalHUD::PlayCavern()
{
    ++CaveTime;
    if (Keys.bJump && (bGrounded || Grace > 0))
    {
        Fall = -12.f;
        Grace = 0;
    }
    if (FMath::Abs(Keys.Steer) > 0.1f)
    {
        Facing = Keys.Steer > 0.f ? 1.f : -1.f;
        HeroX = FMath::Clamp(HeroX + Keys.Steer * 4.f, 20.f, CaveLength - 20.f);
    }
    if (bFighting)
    {
        HeroX = FMath::Max(Arena + 20.f, HeroX); // the door shuts behind you
    }
    else if (HeroX > Arena + 90.f && WardenHealth > 0)
    {
        bFighting = true;
        Crawlers.RemoveAll([](const FCrawler& Crawler) { return Crawler.X >= Arena; });
    }

    const float OldFeet = Feet;
    Fall = FMath::Min(12.f, Fall + 0.6f);
    Feet += Fall;
    bGrounded = false;
    bool bOverPit = false;
    bool bNearPit = false;
    for (const float Pit : Pits)
    {
        bOverPit |= HeroX > Pit + 8.f && HeroX < Pit + 82.f;
        bNearPit |= HeroX > Pit - 40.f && HeroX < Pit + 130.f;
    }
    auto Land = [this, OldFeet](float Height, float From, float To)
    {
        if (Fall >= 0.f && OldFeet <= Height && Height <= Feet && HeroX > From && HeroX < To)
        {
            Feet = Height;
            Fall = 0.f;
            bGrounded = true;
        }
    };
    for (const FSpan& Ledge : Ledges)
    {
        Land(Ledge.Top, Ledge.Left - 8.f, Ledge.Left + Ledge.Width + 8.f);
    }
    if (!bOverPit)
    {
        Land(Ground, 0.f, CaveLength);
    }
    Grace = bGrounded ? 10 : FMath::Max(Grace - 1, 0);
    if (bGrounded && Feet == Ground && !bNearPit)
    {
        SafeX = HeroX; // where you come back after a fall
    }
    if (Feet > 740.f)
    {
        CavernHurt();
        HeroX = SafeX;
        Feet = Ground;
        Fall = 0.f;
    }
    HeroSafe = FMath::Max(HeroSafe - 1, 0);

    // the blaster
    Delay = FMath::Max(Delay - 1, 0);
    if (Keys.bFire && Delay == 0)
    {
        Bullets.Add(FShot{HeroX + Facing * 24.f, Feet - 18.f, Facing * 16.f, 0.f, 60, 1.f, false, 0.f});
        Delay = 18;
    }
    for (int32 Index = Bullets.Num() - 1; Index >= 0; --Index)
    {
        FShot& Shot = Bullets[Index];
        Shot.X += Shot.SpeedX;
        bool bGone = --Shot.Life <= 0;
        for (int32 Which = Crawlers.Num() - 1; Which >= 0 && !bGone; --Which)
        {
            if (FMath::Abs(Crawlers[Which].X - Shot.X) < 24.f && FMath::Abs(Crawlers[Which].Top - 11.f - Shot.Y) < 24.f)
            {
                Sparkle(Crawlers[Which].X, Crawlers[Which].Top - 11.f, 10);
                Crawlers.RemoveAt(Which);
                bGone = true;
            }
        }
        if (!bGone && bFighting && FMath::Abs(Shot.X - WardenX) < 50.f && Shot.Y > WardenFeet - 95.f && Shot.Y < WardenFeet)
        {
            WardenHealth -= 2;
            Sparkle(Shot.X, Shot.Y, 8);
            bGone = true;
        }
        if (bGone)
        {
            Bullets.RemoveAt(Index);
        }
    }

    for (FCrawler& Crawler : Crawlers)
    {
        Crawler.X += Crawler.Way * 1.2f;
        if (Crawler.X <= Crawler.From + 15.f || Crawler.X >= Crawler.To - 15.f)
        {
            Crawler.Way *= -1.f;
        }
        if (HeroSafe == 0 && FMath::Square(Crawler.X - HeroX) + FMath::Square(Crawler.Top - 11.f - (Feet - 18.f)) < 26.f * 26.f)
        {
            CavernHurt();
        }
    }

    if (bFighting)
    {
        WardenFacing = HeroX > WardenX ? 1.f : -1.f;
        WardenX = FMath::Clamp(WardenX + WardenFacing * 1.5f, Arena + 60.f, CaveLength - 60.f);
        if (CaveTime % 150 == 0 && WardenFeet == Ground)
        {
            WardenFall = -13.f; // leap
        }
        WardenFall += 0.6f;
        WardenFeet = FMath::Min(Ground, WardenFeet + WardenFall);
        if (CaveTime % 80 == 0) // spit an orb at you
        {
            const float X = WardenX + WardenFacing * 50.f;
            const float Y = WardenFeet - 40.f;
            const float Far = FMath::Max(FMath::Sqrt(FMath::Square(HeroX - X) + FMath::Square(Feet - 18.f - Y)), 1.f);
            Orbs.Add(FOrb{X, Y, (HeroX - X) / Far * 4.5f, (Feet - 18.f - Y) / Far * 4.5f});
        }
        if (HeroSafe == 0 && FMath::Abs(HeroX - WardenX) < 52.f && FMath::Abs(Feet - WardenFeet) < 55.f)
        {
            CavernHurt();
        }
        for (int32 Index = Orbs.Num() - 1; Index >= 0; --Index)
        {
            FOrb& Orb = Orbs[Index];
            Orb.X += Orb.SpeedX;
            Orb.Y += Orb.SpeedY;
            const bool bHit = HeroSafe == 0 && FMath::Square(Orb.X - HeroX) + FMath::Square(Orb.Y - (Feet - 18.f)) < 400.f;
            if (bHit)
            {
                CavernHurt();
            }
            if (bHit || Orb.X < Arena || Orb.X > CaveLength || Orb.Y < 0.f || Orb.Y > 700.f)
            {
                Orbs.RemoveAt(Index);
            }
        }
        if (WardenHealth <= 0)
        {
            bFighting = false;
            Orbs.Reset();
            Sparkle(WardenX, WardenFeet - 40.f, 60);
        }
    }

    // beat the boss, then walk to the crystal cage
    if (WardenHealth <= 0 && HeroX > CaveLength - 134.f && HeroX < CaveLength - 36.f && Feet > Ground - 40.f)
    {
        State = EState::Rescue;
        Scene = 0;
        return;
    }
    if (Hearts <= 0)
    {
        if (Lives > 0) // spend a spare life and carry on
        {
            --Lives;
            Hearts = 3;
            HeroSafe = 150;
        }
        else
        {
            LeaveCavern(false);
        }
    }
}

void ARoyalHUD::PlayRescue()
{
    // nothing can be pressed until it ends
    if (++Scene >= SceneEnd)
    {
        LeaveCavern(true);
    }
}

void ARoyalHUD::Paint(const FArt& Art, float CenterX, float Bottom, bool bFlip)
{
    const int32 Columns = FCStringAnsi::Strlen(Art.Rows[0]);
    const float StartX = CenterX - Columns * 3.f / 2.f;
    const float StartY = Bottom - Art.Count * 3.f;
    for (int32 Row = 0; Row < Art.Count; ++Row)
    {
        for (int32 Column = 0; Column < Columns; ++Column)
        {
            const char Letter = Art.Rows[Row][Column];
            for (int32 Color = 0; Art.Letters[Color] != '\0'; ++Color)
            {
                if (Art.Letters[Color] == Letter)
                {
                    const int32 At = bFlip ? Columns - 1 - Column : Column;
                    Box(StartX + At * 3.f, StartY + Row * 3.f, 3.f, 3.f, Art.Colors[Color]);
                    break;
                }
            }
        }
    }
}

void ARoyalHUD::DrawAge()
{
    Words(TEXT("18+"), 300.f, 110.f, FColor(255, 90, 130), 6.f);
    Words(TEXT("ADULTS ONLY"), 300.f, 240.f, FColor(255, 255, 255), 2.5f);
    Words(TEXT("Are you 18 or older?"), 300.f, 330.f, FColor(200, 200, 240), 1.5f);
    Box(70.f, 420.f, 460.f, 64.f, FColor(30, 110, 60));
    Box(70.f, 506.f, 460.f, 64.f, FColor(130, 30, 90));
    Words(TEXT("1   Yes, I am 18 or older"), 300.f, 438.f, FColor(255, 255, 255), 1.4f);
    Words(TEXT("2   No, close the game"), 300.f, 524.f, FColor(255, 255, 255), 1.4f);
}

void ARoyalHUD::DrawCavern()
{
    const float Lowest = bFighting ? Arena : 0.f;
    const float Cam = FMath::Clamp(HeroX - ViewW / 2.f, Lowest, CaveLength - ViewW);
    const FColor Rock(70, 45, 95);
    const FColor Crystal(140, 225, 255);
    for (int32 Index = 0; Index < 40; ++Index) // crystals on the far wall, drifting slowly
    {
        const float X = FMath::Fmod(Index * 97.f - Cam * 0.3f + 1800.f, 640.f) - 20.f;
        Box(X, 90.f + FMath::Fmod(Index * 61.f, 500.f), 4.f, 10.f, FColor(70, 60, 130));
    }
    // the floor, broken by pits
    float From = 0.f;
    for (const float Pit : Pits)
    {
        Box(From - Cam, Ground, Pit - From, 60.f, Rock);
        From = Pit + 90.f;
    }
    Box(From - Cam, Ground, CaveLength - From, 60.f, Rock);
    for (const FSpan& Ledge : Ledges)
    {
        Box(Ledge.Left - Cam, Ledge.Top, Ledge.Width, 16.f, Rock);
        Box(Ledge.Left - Cam, Ledge.Top, Ledge.Width, 4.f, FColor(150, 110, 200));
    }
    for (const FCrawler& Crawler : Crawlers)
    {
        Paint(BugArt, Crawler.X - Cam, Crawler.Top, Crawler.Way < 0.f);
    }
    // the princess in her crystal cage
    const FPrincess& Princess = Princesses[Rescued % static_cast<int32>(UE_ARRAY_COUNT(Princesses))];
    const float CageX = CaveLength - 85.f - Cam;
    Paint(Princess.Art, CageX, Ground, false);
    for (int32 Bar = -30; Bar <= 30; Bar += 15)
    {
        Box(CageX + Bar, Ground - 72.f, 3.f, 72.f, Crystal);
    }
    Box(CageX - 33.f, Ground - 78.f, 69.f, 4.f, Crystal);
    if (WardenHealth > 0)
    {
        Paint(WardenArt, WardenX - Cam, WardenFeet + 4.f, WardenFacing < 0.f);
    }
    for (const FShot& Shot : Bullets)
    {
        Box(Shot.X - Cam - 6.f, Shot.Y - 3.f, 12.f, 6.f, FColor(255, 220, 90));
    }
    for (const FOrb& Orb : Orbs)
    {
        Box(Orb.X - Cam - 6.f, Orb.Y - 6.f, 12.f, 12.f, FColor(255, 80, 170));
    }
    for (const FSpark& Spark : Sparks)
    {
        Box(Spark.X - Cam, Spark.Y, 3.f, 3.f, FColor(255, 196, 70));
    }
    if (HeroSafe / 6 % 2 == 0)
    {
        Paint(HeroArt[static_cast<int32>(HeroX + Feet) / 14 % 2], HeroX - Cam, Feet + 2.f, Facing < 0.f);
    }

    Words(FString::Printf(TEXT("Hearts %d    Lives %d"), FMath::Max(Hearts, 0), Lives), 300.f, 8.f, FColor(255, 255, 255), 1.3f);
    Words(WardenHealth > 0 ? TEXT("Head right to the boss") : TEXT("Open the cage!"), 300.f, 36.f, FColor(255, 196, 70), 1.2f);
    if (bFighting)
    {
        Box(150.f, 70.f, 300.f, 12.f, FColor(80, 30, 30));
        Box(150.f, 70.f, 300.f * FMath::Max(WardenHealth, 0) / 14.f, 12.f, FColor(255, 70, 90));
    }
    const TCHAR* const Buttons[] = {TEXT("<"), TEXT(">"), TEXT("JUMP (J)"), TEXT("FIRE (Space)")};
    for (int32 Index = 0; Index < 4; ++Index)
    {
        Words(Buttons[Index], 75.f + Index * 150.f, 662.f, FColor(255, 255, 255), 1.1f);
    }
}

void ARoyalHUD::DrawRescue()
{
    const FPrincess& Princess = Princesses[Rescued % static_cast<int32>(UE_ARRAY_COUNT(Princesses))];
    if (Scene < 150) // the cage opens
    {
        Box(0.f, 480.f, 600.f, 220.f, FColor(92, 74, 130));
        Paint(Princess.Art, 360.f, 480.f, false);
        if (Scene < 60)
        {
            for (int32 Bar = -30; Bar <= 30; Bar += 15)
            {
                Box(360.f + Bar, 408.f, 3.f, 72.f, FColor(140, 225, 255));
            }
        }
        Paint(HeroArt[Scene / 10 % 2], 80.f + FMath::Min(1.f, Scene / 130.f) * 210.f, 480.f, false);
        Words(FString::Printf(TEXT("Princess %s rescued!"), Princess.Name), 300.f, 120.f, FColor(255, 196, 70), 1.8f);
    }
    else if (Scene < 270) // flying home
    {
        for (int32 Index = 0; Index < 70; ++Index)
        {
            Box(FMath::Fmod(Index * 71.f, 597.f), FMath::Fmod(Index * 137.f + Scene * (3.f + Index % 3), 700.f), 3.f, 3.f, FColor(200, 190, 240));
        }
        Sprite(ShipArtRows, ShipArtCount, 300.f, 520.f - (Scene - 150) * 2.f, FColor(255, 190, 60), FColor(255, 190, 60));
        Words(TEXT("Flying home..."), 300.f, 120.f, FColor(255, 255, 255), 1.8f);
    }
    else // a slow dance by lamplight
    {
        Box(0.f, 0.f, 600.f, 700.f, FColor(48, 24, 40));
        Box(0.f, 482.f, 600.f, 218.f, FColor(96, 58, 50));
        Box(60.f, 180.f, 130.f, 130.f, FColor(16, 12, 44));
        Box(440.f, 300.f, 60.f, 40.f, FColor(255, 196, 70));
        Box(466.f, 340.f, 8.f, 142.f, FColor(60, 40, 40));
        const float Sway = FMath::Sin((Scene - 270) / 35.f) * 40.f;
        const float Near = Scene < 500 ? 36.f : FMath::Max(18.f, 36.f - (Scene - 500) / 2.f); // they lean closer
        Paint(HeroArt[0], 270.f + Sway - Near, 482.f, false);
        Paint(Princess.Art, 270.f + Sway + Near, 482.f, false);
        if (Scene > 520)
        {
            const float X = 270.f + Sway;
            const float Y = 390.f - (Scene - 520) / 3.f;
            const FColor Pink(255, 90, 140);
            Box(X - 12.f, Y - 9.f, 9.f, 9.f, Pink);
            Box(X + 3.f, Y - 9.f, 9.f, 9.f, Pink);
            Box(X - 12.f, Y, 24.f, 6.f, Pink);
            Box(X - 6.f, Y + 6.f, 12.f, 6.f, Pink);
        }
        Words(TEXT("A dance by lamplight"), 300.f, 90.f, FColor(255, 255, 255), 1.8f);
        if (Scene > 560)
        {
            DrawRect(FLinearColor(0.f, 0.f, 0.f, FMath::Min(1.f, (Scene - 560) / 36.f)), Left, Top, 600.f * Zoom, 700.f * Zoom);
        }
    }
}
