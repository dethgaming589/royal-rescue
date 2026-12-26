#!/bin/sh
# Builds the Android app the same way as Summer Riichi: a full-screen web view that
# runs the game's Python with Pyodide, so it works without internet.
# Needs: python3 with pygame-ce, curl, a JDK, and Android's aapt, zipalign, apksigner
# and dx (on Ubuntu: aapt zipalign apksigner dalvik-exchange libandroid-23-java).
# To sign with your own key (so updates install over the old app):
#   KEYSTORE=/path/to/your.keystore KEYPASS=its-password ./build_apk.sh
# Without one, a temporary key is made.
set -e
cd "$(dirname "$0")"
. ./app.conf
: "${ANDROID_JAR:=/usr/lib/android-sdk/platforms/android-23/android.jar}"
rm -rf out; mkdir -p out/cls out/res/drawable-xxxhdpi out/assets/web/game out/assets/web/pyodide
WEB=out/assets/web

# Pyodide and its pygame-ce, checked against the lock file Pyodide ships
: "${PYODIDE_DIR:=}"
for f in pyodide.js pyodide.asm.js pyodide.asm.wasm python_stdlib.zip pyodide-lock.json; do
    if [ -n "$PYODIDE_DIR" ]; then cp "$PYODIDE_DIR/$f" $WEB/pyodide/
    else curl -sSfL -o $WEB/pyodide/$f "https://cdn.jsdelivr.net/pyodide/v0.27.7/full/$f"; fi
done
python3 - "$WEB/pyodide" "$PYODIDE_DIR" <<'PY'
import hashlib, json, shutil, sys, urllib.request
folder, local = sys.argv[1:]
package = json.load(open(folder + "/pyodide-lock.json"))["packages"]["pygame-ce"]
name = package["file_name"]
if local:
    shutil.copy(f"{local}/{name}", folder)
else:
    urllib.request.urlretrieve("https://cdn.jsdelivr.net/pyodide/v0.27.7/full/" + name, f"{folder}/{name}")
assert hashlib.sha256(open(f"{folder}/{name}", "rb").read()).hexdigest() == package["sha256"], "bad download"
PY

# the game, its title pictures, and its music and sounds made in advance
cp "../$SCRIPT" $WEB/game/game.py
cp ../intro_video.dat $WEB/game/
python3 bake_audio.py "../$SCRIPT" $WEB/game/audio.dat
cp loader.py asyncify.py $WEB/game/
echo '{"game": ["game.py", "intro_video.dat", "audio.dat"], "app": ["loader.py", "asyncify.py"]}' > $WEB/game/files.json
sed -e "s/@NAME@/$NAME/g" -e "s/@TITLE@/$TITLE/g" -e "s/@ID@/$PACKAGE/g" index.html > $WEB/index.html

cp -r res/values out/res/
cp icon.png out/res/drawable-xxxhdpi/icon.png
sed -e "s/@PACKAGE@/$PACKAGE/" -e "s/@NAME@/$NAME/" AndroidManifest.xml > out/AndroidManifest.xml
aapt package -f -M out/AndroidManifest.xml -S out/res -A out/assets -I "$ANDROID_JAR" -0 arsc -F out/base.apk
javac --release 8 -Xlint:-options -cp "$ANDROID_JAR" -d out/cls src/com/dethdatgamer/game/*.java
dalvik-exchange --dex --min-sdk-version=24 --output=out/classes.dex out/cls
(cd out && aapt add base.apk classes.dex > /dev/null)
zipalign -f 4 out/base.apk out/aligned.apk
if [ -z "$KEYSTORE" ]; then
    KEYSTORE=$PWD/out/temp.keystore; KEYPASS=temporary
    keytool -genkeypair -keystore "$KEYSTORE" -storepass $KEYPASS -keypass $KEYPASS -alias key \
        -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Deth Media" 2>/dev/null
fi
apksigner sign --ks "$KEYSTORE" --ks-pass "pass:$KEYPASS" --out "$APK" out/aligned.apk
rm -rf out "$APK.idsig"
echo "Built $APK"
