#!/bin/bash
# Builds the Unreal version of Royal Rescue into an Android APK.
#   bash make-apk.sh                          finds Unreal by itself
#   UE=/path/to/UnrealEngine bash make-apk.sh uses the Unreal you name
#   CONFIG=Shipping bash make-apk.sh          a final build instead of a test build
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
project="$here/RoyalRescue.uproject"
config="${CONFIG:-Development}"

ue="${UE:-}"
if [ -z "$ue" ]; then
    for try in "$HOME/UnrealEngine" "$HOME"/UnrealEngine* "$HOME"/Unreal* "$HOME"/Downloads/*nreal* /opt/unreal-engine /opt/*nreal*; do
        if [ -f "$try/Engine/Build/BatchFiles/RunUAT.sh" ]; then ue="$try"; break; fi
    done
fi
uat="$ue/Engine/Build/BatchFiles/RunUAT.sh"
if [ -z "$ue" ] || [ ! -f "$uat" ]; then
    echo "Unreal Engine was not found."
    echo "Get Unreal Engine 5.8 for Linux from https://www.unrealengine.com/linux and extract it into ~/UnrealEngine,"
    echo "or say where it is:  UE=/path/to/UnrealEngine bash make-apk.sh"
    exit 1
fi
echo "Unreal: $ue"

# Unreal's installer writes these settings for bash, so pick them up when started from fish as well
if [ -z "${ANDROID_HOME:-}" ]; then
    eval "$(cat "$HOME/.profile" "$HOME/.bash_profile" "$HOME/.bashrc" 2>/dev/null | grep -E '^(export )?(ANDROID_HOME|ANDROID_SDK_ROOT|JAVA_HOME|NDKROOT|NDK_ROOT)=' | sed 's/^export //; s/^/export /' || true)"
fi
sdk="${ANDROID_HOME:-}"
if [ -z "$sdk" ] || [ ! -d "$sdk" ]; then
    echo "The Android tools are not set up yet. Run this, answer Y to the license, then log out and back in:"
    echo "  bash \"$uat\" Turnkey -Command=InstallSDK -platform=Android -SdkType=Full -BestAvailable"
    exit 1
fi
echo "Android tools: $sdk"

mkdir -p "$here/Saved"
log="$here/Saved/make-apk.log"
echo "Building. The first time can take a long while. Log: $log"

echo "== 1 of 2: compiling the game for the editor"
if ! bash "$ue/Engine/Build/BatchFiles/Linux/Build.sh" RoyalRescueEditor Linux Development -project="$project" 2>&1 | tee "$log"; then
    echo; echo "The game did not compile. The errors:"; grep -E "error:|error C|ERROR:" "$log" | head -20 || true
    exit 1
fi

echo "== 2 of 2: making the APK"
if ! bash "$uat" BuildCookRun -project="$project" -platform=Android -cookflavor=ASTC -clientconfig="$config" \
    -build -cook -stage -pak -package -archive -archivedirectory="$here/Saved/APK" -unattended -utf8output 2>&1 | tee -a "$log"; then
    echo; echo "The APK was not made. The errors:"; grep -E "error:|ERROR:|Error:" "$log" | tail -20 || true
    exit 1
fi

apk="$(find "$here/Saved/APK" -name '*.apk' -printf '%T@ %p\n' 2>/dev/null | sort -n | tail -n 1 | cut -d' ' -f2-)"
[ -n "$apk" ] || { echo "Unreal finished but left no APK. See $log"; exit 1; }
cp "$apk" "$here/RoyalRescue-Unreal.apk"
echo; echo "Done: $here/RoyalRescue-Unreal.apk"
