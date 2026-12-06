#!/usr/bin/env python3
"""Patch Flutter-generated android/ and ios/ files with BLE permissions and SDK settings."""

from pathlib import Path
import plistlib
import re


ROOT = Path(__file__).resolve().parent.parent


def patch_android_manifest() -> None:
    manifest_path = ROOT / "android" / "app" / "src" / "main" / "AndroidManifest.xml"
    if not manifest_path.exists():
        return

    text = manifest_path.read_text(encoding="utf-8")

    if 'xmlns:tools=' not in text:
        text = text.replace(
            '<manifest xmlns:android="http://schemas.android.com/apk/res/android"',
            '<manifest xmlns:android="http://schemas.android.com/apk/res/android"\n    xmlns:tools="http://schemas.android.com/tools"',
            1,
        )

    permissions = [
        '<uses-permission android:name="android.permission.BLUETOOTH_SCAN" android:usesPermissionFlags="neverForLocation" tools:targetApi="s" />',
        '<uses-permission android:name="android.permission.BLUETOOTH_CONNECT" />',
        '<uses-permission android:name="android.permission.BLUETOOTH" android:maxSdkVersion="30" />',
        '<uses-permission android:name="android.permission.BLUETOOTH_ADMIN" android:maxSdkVersion="30" />',
        '<uses-permission android:name="android.permission.ACCESS_FINE_LOCATION" android:maxSdkVersion="30" />',
        '<uses-feature android:name="android.hardware.bluetooth_le" android:required="true" />',
    ]

    missing = [p for p in permissions if p.split('"')[1] not in text]
    if missing:
        block = "    " + "\n    ".join(missing) + "\n\n    <application"
        text = text.replace("<application", block, 1)

    text = re.sub(r'android:label="[^"]*"', 'android:label="Moto Smartkey"', text, count=1)
    manifest_path.write_text(text, encoding="utf-8")
    print(f"Patched {manifest_path}")


def patch_android_gradle() -> None:
    for name in ("build.gradle.kts", "build.gradle"):
        gradle_path = ROOT / "android" / "app" / name
        if not gradle_path.exists():
            continue
        text = gradle_path.read_text(encoding="utf-8")
        # Ensure minSdk is at least 23 for modern BLE & permission plugins
        text = re.sub(r"minSdk\s*=\s*flutter\.minSdkVersion", "minSdk = 23", text)
        text = re.sub(r"minSdkVersion\s+flutter\.minSdkVersion", "minSdkVersion 23", text)
        gradle_path.write_text(text, encoding="utf-8")
        print(f"Patched {gradle_path}")


def patch_ios_plist() -> None:
    plist_path = ROOT / "ios" / "Runner" / "Info.plist"
    if not plist_path.exists():
        return

    with plist_path.open("rb") as f:
        data = plistlib.load(f)

    desc = "Ứng dụng cần quyền Bluetooth để kết nối và điều khiển khóa xe máy ESP32."
    data["NSBluetoothAlwaysUsageDescription"] = desc
    data["NSBluetoothPeripheralUsageDescription"] = desc
    data["CFBundleDisplayName"] = "Moto Smartkey"

    bg_modes = list(data.get("UIBackgroundModes", []))
    if "bluetooth-central" not in bg_modes:
        bg_modes.append("bluetooth-central")
    data["UIBackgroundModes"] = bg_modes

    with plist_path.open("wb") as f:
        plistlib.dump(data, f)
    print(f"Patched {plist_path}")


def patch_ios_podfile() -> None:
    podfile_path = ROOT / "ios" / "Podfile"
    if not podfile_path.exists():
        return

    text = podfile_path.read_text(encoding="utf-8")
    text = re.sub(
        r"^#\s*platform\s*:ios,\s*'[^']+'",
        "platform :ios, '13.0'",
        text,
        flags=re.MULTILINE,
    )
    podfile_path.write_text(text, encoding="utf-8")
    print(f"Patched {podfile_path}")


if __name__ == "__main__":
    patch_android_manifest()
    patch_android_gradle()
    patch_ios_plist()
    patch_ios_podfile()
