#!/usr/bin/env bash
# Builds breachpoint.apk with the NDK and SDK tools only. Needs ANDROID_HOME and ANDROID_NDK_HOME.
set -euo pipefail
cd "$(dirname "$0")"
BT=$(ls -d "$ANDROID_HOME"/build-tools/* | sort -V | tail -1)
JAR=$(ls -d "$ANDROID_HOME"/platforms/android-*/android.jar | sort -V | tail -1)
rm -rf out && mkdir -p out/apk
for abi in arm64-v8a armeabi-v7a; do
  cmake -S . -B "out/$abi" -DCMAKE_BUILD_TYPE=Release -DANDROID_ABI=$abi -DANDROID_PLATFORM=android-26 -DANDROID_STL=c++_static \
    -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake"
  cmake --build "out/$abi" -j
  mkdir -p "out/apk/lib/$abi" && cp "out/$abi/libbreachpoint.so" "out/apk/lib/$abi/"
done
"$BT/aapt2" compile --dir res -o out/res.zip
"$BT/aapt2" link -I "$JAR" --manifest AndroidManifest.xml -A assets -o out/unaligned.apk out/res.zip
(cd out/apk && zip -qr ../unaligned.apk lib)
"$BT/zipalign" -f -p 4 out/unaligned.apk out/aligned.apk
# a throwaway debug key: fine for side-loading, not for a store
keytool -genkeypair -keystore out/debug.keystore -storepass android -keypass android -alias debug -keyalg RSA -keysize 2048 -validity 10000 -dname CN=Debug
"$BT/apksigner" sign --ks out/debug.keystore --ks-pass pass:android --out breachpoint.apk out/aligned.apk
"$BT/apksigner" verify breachpoint.apk
