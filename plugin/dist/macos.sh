#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# The macOS package, from build/plugin: build/out/Pleroma-VERSION-macOS.pkg. It puts the Audio Unit and the VST3 where every DAW
# looks, and the app in Applications. Signed only for this Mac's own check (ad hoc): there is no paid Apple certificate.
set -eu
cd "$(dirname "$0")/../.."
v=$(sed -n 's/^#define APP_VERSION "\(.*\)"/\1/p' app/app.h)
a=build/plugin/Pleroma_artefacts/Release
rm -rf build/pkg build/out
mkdir -p build/pkg/res build/out
cp plugin/dist/README.txt build/pkg/res/readme.txt
cp LICENSE build/pkg/res/license.txt

# one package for each: they share one bundle identifier (JUCE's way), and in one package the installer left the Audio Unit out
part() {   # NAME, what it is, the folder it goes to
  mkdir -p "build/pkg/$1$3"
  cp -R "$2" "build/pkg/$1$3/"
  codesign --force --deep --sign - "build/pkg/$1$3/$(basename "$2")"
  pkgbuild --analyze --root "build/pkg/$1" "build/pkg/$1.plist" >/dev/null
  # it goes there and nowhere else, whatever other copy macOS knows of, and over an older or a newer one
  for k in BundleIsRelocatable BundleIsVersionChecked; do
    /usr/libexec/PlistBuddy -c "Delete :0:$k" "build/pkg/$1.plist" 2>/dev/null || true
    /usr/libexec/PlistBuddy -c "Add :0:$k bool false" "build/pkg/$1.plist"
  done
  pkgbuild --root "build/pkg/$1" --component-plist "build/pkg/$1.plist" --identifier "io.github.bestchickcorea.pleroma.pkg.$1" \
    --version "${v%%-*}" --install-location / "build/pkg/$1.pkg" >/dev/null
}
part au "$a/AU/Pleroma.component" /Library/Audio/Plug-Ins/Components
part vst3 "$a/VST3/Pleroma.vst3" /Library/Audio/Plug-Ins/VST3
part app "$a/Standalone/Pleroma.app" /Applications

cat > build/pkg/dist.xml <<X
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="1">
  <title>Pleroma $v</title>
  <readme file="readme.txt"/>
  <license file="license.txt"/>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <volume-check><allowed-os-versions><os-version min="11.0"/></allowed-os-versions></volume-check>
  <choices-outline><line choice="all"/></choices-outline>
  <choice id="all" title="Pleroma">
$(for n in au vst3 app; do echo "    <pkg-ref id=\"io.github.bestchickcorea.pleroma.pkg.$n\"/>"; done)
  </choice>
$(for n in au vst3 app; do echo "  <pkg-ref id=\"io.github.bestchickcorea.pleroma.pkg.$n\" version=\"${v%%-*}\">$n.pkg</pkg-ref>"; done)
</installer-gui-script>
X
productbuild --distribution build/pkg/dist.xml --resources build/pkg/res --package-path build/pkg "build/out/Pleroma-$v-macOS.pkg" >/dev/null
ls -la build/out
