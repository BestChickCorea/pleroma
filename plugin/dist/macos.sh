#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# The macOS package, from build/plugin: build/out/Pleroma-VERSION-macOS.pkg. It puts the Audio Unit and the VST3 where every DAW
# looks, and the app in Applications. Signed only for this Mac's own check (ad hoc): there is no paid Apple certificate.
set -eu
cd "$(dirname "$0")/../.."
v=$(sed -n 's/^#define APP_VERSION "\(.*\)"/\1/p' app/app.h)
a=build/plugin/Pleroma_artefacts/Release
rm -rf build/pkg build/out
mkdir -p build/pkg/root/Library/Audio/Plug-Ins/Components build/pkg/root/Library/Audio/Plug-Ins/VST3 build/pkg/root/Applications build/pkg/res build/out
cp -R "$a/AU/Pleroma.component" build/pkg/root/Library/Audio/Plug-Ins/Components/
cp -R "$a/VST3/Pleroma.vst3" build/pkg/root/Library/Audio/Plug-Ins/VST3/
cp -R "$a/Standalone/Pleroma.app" build/pkg/root/Applications/
for b in build/pkg/root/Library/Audio/Plug-Ins/*/Pleroma.* build/pkg/root/Applications/Pleroma.app; do codesign --force --deep --sign - "$b"; done
cp plugin/dist/README.txt build/pkg/res/readme.txt
cp LICENSE build/pkg/res/license.txt
# (not relocatable: an old copy elsewhere must not draw the new one to it)
pkgbuild --analyze --root build/pkg/root build/pkg/parts.plist >/dev/null
i=0
while /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" build/pkg/parts.plist 2>/dev/null; do i=$((i + 1)); done
pkgbuild --root build/pkg/root --component-plist build/pkg/parts.plist --identifier io.github.bestchickcorea.pleroma.pkg \
  --version "${v%%-*}" --install-location / build/pkg/pleroma.pkg >/dev/null
cat > build/pkg/dist.xml <<X
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="1">
  <title>Pleroma $v</title>
  <readme file="readme.txt"/>
  <license file="license.txt"/>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <volume-check><allowed-os-versions><os-version min="11.0"/></allowed-os-versions></volume-check>
  <choices-outline><line choice="all"/></choices-outline>
  <choice id="all" title="Pleroma"><pkg-ref id="io.github.bestchickcorea.pleroma.pkg"/></choice>
  <pkg-ref id="io.github.bestchickcorea.pleroma.pkg" version="${v%%-*}">pleroma.pkg</pkg-ref>
</installer-gui-script>
X
productbuild --distribution build/pkg/dist.xml --resources build/pkg/res --package-path build/pkg "build/out/Pleroma-$v-macOS.pkg" >/dev/null
ls -la build/out
