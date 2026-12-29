# Void Squadron: Royal Rescue in Unreal (first part) - rated 18+

An early Unreal Engine 5.8 remake, written in C++. **It has not been compiled or played yet.**

In it: the 18+ question, space battle with 20 bosses and nine guns, landing beacons, the side-scrolling cavern
with its beetle boss, the rescue scene with 70 princesses, extra lives and a saved top ten.
Not yet: shop, abilities, skill tree, hangar, wormholes, dark holes and voids, other landings, music and sounds.

## Run it

    ~/UnrealEngine/Engine/Build/BatchFiles/Linux/Build.sh RoyalRescueEditor Linux Development -project="$PWD/RoyalRescue.uproject"
    ~/UnrealEngine/Engine/Binaries/Linux/UnrealEditor "$PWD/RoyalRescue.uproject"

Run these from this folder. Change `~/UnrealEngine` if your engine is somewhere else. In the editor, press **Play**, then click the game picture.

## Make the Android APK

Needs Unreal Engine 5.8 with Android support. Works from fish and bash:

    git clone -b unreal https://github.com/dethgaming589/royal-rescue.git ~/royal-rescue-unreal
    bash ~/royal-rescue-unreal/unreal/RoyalRescue/make-apk.sh

It finds Unreal, tells you if the Android tools are missing, and leaves `RoyalRescue-Unreal.apk` in this folder.
It installs beside the Python version, as **Royal Rescue Unreal**. The script has not been run with a real Unreal yet.

## Controls

Space: arrows or A/D move, Space fires, Q/E change guns, R reloads. Fly into a green beacon to land.
Cavern: arrows or A/D run, J or W jumps, Space fires. A controller or a finger also works.
