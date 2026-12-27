#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RoyalHUD.generated.h"

struct FBossArt;
struct FArt;

/** The game: it reads the controls, moves everything and draws it, on the original 600 x 700 field. */
UCLASS()
class ARoyalHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void BeginPlay() override;
    virtual void DrawHUD() override;

private:
    struct FDrone { float X; float Y; float Drift; };
    struct FShot { float X; float Y; float SpeedX; float SpeedY; int32 Life; float Damage; bool bPierce; float Blast; };
    struct FBlast { float X; float Y; int32 Left; };
    struct FSpark { float X; float Y; float SpeedX; float SpeedY; int32 Life; };
    struct FBoss { bool bHere = false; float X = 300.f; float Y = -60.f; float Side = 1.f; float Health = 1.f; float Full = 1.f; int32 Age = 0; int32 Art = 0; };
    struct FEntry { int32 Score; FString Name; };
    struct FKeysNow { float Steer = 0.f; bool bHeld = false; bool bPressed = false; bool bStart = false; bool bReload = false; int32 Swap = 0; int32 Turn = 0; int32 Slot = 0; bool bEnter = false; bool bJump = false; bool bFire = false; int32 Answer = 0; };
    enum class EState { Age, Title, Playing, Initials, Over, Cavern, Rescue };
    struct FCrawler { float X; float Top; float From; float To; float Way; };
    struct FOrb { float X; float Y; float SpeedX; float SpeedY; };

    void StartGame();
    FDrone NewDrone() const;
    void ReadControls();
    void Step();
    void Play();
    void Shoot();
    void AddShot(float Angle, float Speed);
    void FitGun(int32 Number);
    void Reload();
    void MoveBoss();
    void Sparkle(float X, float Y, int32 Count);
    void Explode(float X, float Y);
    void Destroy(int32 Index);
    void Die();
    void EndRun();
    void EditInitials();
    void SaveScores() const;

    void SayYes();
    void StartCavern();
    void PlayCavern();
    void CavernHurt();
    void LeaveCavern(bool bRescued);
    void PlayRescue();
    void DrawCavern();
    void DrawRescue();
    void DrawAge();
    void Paint(const FArt& Art, float CenterX, float Bottom, bool bFlip);

    void DrawField();
    void DrawScores(float Y);
    void Box(float X, float Y, float W, float H, const FColor& Color);
    void Sprite(const char* const* Rows, int32 Count, float CenterX, float CenterY, const FColor& Main, const FColor& Dark);
    void Words(const FString& Text, float CenterX, float Y, const FColor& Color, float Size);

    EState State = EState::Age;

    // the cavern under a landing
    TArray<FCrawler> Crawlers;
    TArray<FShot> Bullets;
    TArray<FOrb> Orbs;
    float HeroX = 140.f;
    float Feet = 640.f;
    float Fall = 0.f;
    float Facing = 1.f;
    float SafeX = 140.f;
    float WardenX = 0.f;
    float WardenFeet = 640.f;
    float WardenFall = 0.f;
    float WardenFacing = -1.f;
    float BeaconX = 0.f;
    float BeaconY = -40.f;
    int32 BeaconWait = 1500;
    bool bBeacon = false;
    bool bGrounded = true;
    bool bFighting = false;
    int32 Grace = 0;
    int32 Hearts = 3;
    int32 HeroSafe = 0;
    int32 WardenHealth = 14;
    int32 CaveTime = 0;
    int32 Scene = 0;
    int32 Rescued = 0;
    FKeysNow Keys;
    TArray<FDrone> Drones;
    TArray<FShot> Shots;
    TArray<FBlast> Blasts;
    TArray<FSpark> Sparks;
    TArray<FEntry> Ladder;
    FBoss Boss;
    float ShipX = 300.f;
    float Velocity = 0.f;
    float Waiting = 0.f;
    float Zoom = 1.f;
    float Left = 0.f;
    float Top = 0.f;
    int32 Ticks = 0;
    int32 Score = 0;
    int32 Lives = 0;
    int32 NextLife = 55;
    int32 NextBoss = 3;
    int32 Safe = 0;
    int32 Hold = 0; // a moment after dying when buttons are ignored, so firing cannot skip a screen

    // the gun in use
    int32 Gun = 0;
    int32 Ammo = 0;
    int32 Delay = 0;
    int32 Loading = 0;
    int32 Queued = 0;
    int32 Beam = 0;
    float BeamX = 0.f;
    float Heat = 0.f;

    FString Initials = TEXT("AAA");
    int32 Slot = 0;
    int32 Place = -1;
    bool bWasTouching = false;
    float TouchX = 0.f;
    float TouchY = 0.f;
};
