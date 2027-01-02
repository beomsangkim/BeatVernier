#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
out=build/mac
vst="$out/BeatVernier.vst3/Contents"
mkdir -p "$vst/MacOS" "$vst/Resources" "$out/pluginterfaces"
cat > "$out/interfaces.cmake" <<'CMAKE'
include(cmake/FetchSource.cmake)
fetch_vst_interfaces("build/mac")
CMAKE
cmake -P "$out/interfaces.cmake"
cp LICENSE licenses/Apache-2.0.txt docs/Hangul-OFL.txt "$vst/Resources/"
cp "$out/pluginterfaces/LICENSE.txt" "$vst/Resources/VST3.txt"
cp macos/Info.plist "$vst/Info.plist"
plutil -replace CFBundlePackageType -string BNDL "$vst/Info.plist"
plutil -replace CFBundleIdentifier -string com.beomsangkim.BeatVernier.vst3 "$vst/Info.plist"
plutil -remove NSMicrophoneUsageDescription "$vst/Info.plist"
cp "$out/BeatVernier.app/Contents/Resources/bunny.icns" "$vst/Resources/"
xcrun clang++ -x objective-c++ -std=c++20 -mmacosx-version-min=12.0 -arch arm64 -arch x86_64 -Os -fobjc-arc -I. -I"$out" \
  -DVST3_API -DBV_PIXEL -bundle windows/Vst3.cpp -framework Cocoa -Wl,-dead_strip -o "$vst/MacOS/BeatVernier"
codesign --force --sign - "$out/BeatVernier.vst3"
codesign --verify --strict "$out/BeatVernier.vst3"
lipo "$vst/MacOS/BeatVernier" -verify_arch arm64 x86_64
xcrun clang++ -std=c++20 -I"$out" tests/mac_vst3.mm -framework Cocoa -o "$out/vst-test"
"$out/vst-test" "$vst/MacOS/BeatVernier"
stage="$out/installer"
mkdir -p "$stage"
ditto "$out/BeatVernier.app" "$stage/BeatVernier.app"
ditto "$out/BeatVernier.vst3" "$stage/BeatVernier.vst3"
ln -sfn /Applications "$stage/Applications"
cp macos/Install.txt tools/trends.html "$stage/"
hdiutil create -ov -format UDZO -volname BeatVernier -srcfolder "$stage" "$out/BeatVernier.dmg"
# The new image can still be busy immediately after creation on macOS runners.
for delay in 1 2 4; do
  if result=$(LC_ALL=C hdiutil verify "$out/BeatVernier.dmg" 2>&1); then
    printf '%s\n' "$result"
    exit 0
  fi
  printf '%s\n' "$result" >&2
  [[ "$result" == *"Resource temporarily unavailable"* ]] || exit 1
  sleep "$delay"
done
hdiutil verify "$out/BeatVernier.dmg"
