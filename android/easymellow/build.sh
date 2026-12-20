#!/bin/sh
# GREEN PHONE EDIT: builds the Easy Mellow APK with the Android SDK tools only. Usage: build.sh out.apk
set -e
OUT=$(realpath -m "$1"); cd "$(dirname "$0")"
BT=$(ls -d "$ANDROID_HOME"/build-tools/[0-9]* | grep -E '/[0-9.]+$' | sort -V | tail -1)
JAR=$(ls "$ANDROID_HOME"/platforms/android-*/android.jar | grep -E 'android-[0-9]+/' | sort -V | tail -1)
T=$(mktemp -d); mkdir "$T/cls"
"$BT/aapt2" compile --dir res -o "$T/res.zip"
"$BT/aapt2" link -I "$JAR" --manifest AndroidManifest.xml -A assets -o "$T/a.apk" "$T/res.zip"
javac -source 11 -target 11 -classpath "$JAR" -d "$T/cls" src/app/easymellow/*.java
"$BT/d8" --release --min-api 26 --lib "$JAR" --output "$T" $(find "$T/cls" -name '*.class')
(cd "$T" && zip -q a.apk classes.dex)
"$BT/zipalign" -f 4 "$T/a.apk" "$T/b.apk"
# a fresh key for each build, so no private key sits in a public repo
keytool -genkeypair -keystore "$T/k.p12" -storetype PKCS12 -storepass easymellow -alias a -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Easy Mellow" >/dev/null 2>&1
"$BT/apksigner" sign --ks "$T/k.p12" --ks-pass pass:easymellow --out "$OUT" "$T/b.apk"
"$BT/apksigner" verify "$OUT"; ls -la "$OUT"
