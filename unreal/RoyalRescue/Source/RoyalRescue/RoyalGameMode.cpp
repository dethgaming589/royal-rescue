#include "RoyalGameMode.h"
#include "RoyalHUD.h"

ARoyalGameMode::ARoyalGameMode()
{
    HUDClass = ARoyalHUD::StaticClass();
    DefaultPawnClass = nullptr; // the whole game is drawn by the HUD
}
