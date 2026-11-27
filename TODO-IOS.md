# iOS release readiness

**Completion: 44% (4 of 9 checklist items verified complete).** Count only checked top-level items; incomplete and unverified items count as zero. Xcode reported a successful archive and upload on 22 November 2026; App Store Connect processing and TestFlight installation remain unverified.

## Checklist

- [x] Xcode and iOS SDK release build — **complete locally**
- [x] ARM64 device build output — **complete for Release archive**
- [x] SDL2 static integration — **complete for Release archive**
- [x] Distribution signing, archive and upload — **complete per Xcode**
- [ ] App and SDK privacy manifests — **unverified**
- [ ] Privacy, ads and App Store declarations — **unverified**
- [ ] Lifecycle and device testing — **unverified**
- [ ] TestFlight installation and testing — **unverified**
- [ ] App Store release readiness — **unverified**

## Detailed items and verification criteria

### 1. Xcode and iOS SDK release build — complete locally

- **Complete:** Xcode 26.2 produced a successful `Release` archive for `generic/platform=iOS` on 22 November 2026 at `build/ios/AngelBall.xcarchive`. The project uses the iPhoneOS SDK and an iOS 13.0 deployment target.
- **Unverified:** App Store Connect's post-upload processing and any later SDK requirement at public submission time.
- **Verify:** Check the uploaded build's processing status and warnings in App Store Connect, then repeat the archive with the submission-time Xcode if required.

### 2. ARM64 device output — complete for Release archive

- **Complete:** `lipo -info` reports `arm64` for the archived `Angel Ball.app/Angel Ball` executable. `Makefile.ios` sets `CMAKE_OSX_ARCHITECTURES=arm64` for SDL2 and Jolt.
- **Unverified:** Installation and behaviour of the uploaded build on a supported iPhone.
- **Verify:** Install it through TestFlight, launch it and check gameplay and ads on device.

### 3. SDL2 integration — complete for Release archive

- **Complete:** `Makefile.ios` builds SDL2 as a static iOS library; the Xcode project links `-lSDL2` and `-lSDL2main`, and the Release archive linked successfully after ImGui was removed.
- **Unverified:** SDL2 lifecycle behaviour in the uploaded build.
- **Verify:** Install through TestFlight and test launch, controls, audio, backgrounding and foregrounding.

### 4. Distribution signing, archive and upload — complete per Xcode

- **Complete:** The project uses automatic signing with team `5ZNBB58RYW` and bundle ID `dev.luke10x.angelball`. `xcodebuild archive` succeeded; `xcodebuild -exportArchive` with App Store Connect upload destination reported `Uploaded ios-project` and `EXPORT SUCCEEDED` on 22 November 2026.
- **Unverified:** App Store Connect processing, availability for testers and Apple's final validation. The archive's signing identity was Apple Development; Xcode handled export/upload signing automatically.
- **Warning:** Xcode reported missing dSYMs for Google Mobile Ads and User Messaging Platform frameworks. Upload succeeded, but those frameworks may have less useful crash symbolication.
- **Verify:** Check the build under TestFlight in App Store Connect, resolve any processing or compliance issues, and install the processed build on device.

### 5. App and SDK privacy manifests — unverified

- **Complete in local dependencies only:** The local Google Mobile Ads and User Messaging Platform frameworks contain `PrivacyInfo.xcprivacy` files.
- **Unverified:** Whether the game itself requires a privacy manifest, whether all SDK manifests are present in the final archive, and whether required-reason API declarations are accurate. No app-level `PrivacyInfo.xcprivacy` was found under `ios-project`.
- **Verify:** Audit app and SDK API usage against current Apple requirements; add an app manifest if needed, then inspect the signed archive's merged privacy report and resolve validation warnings.

### 6. Privacy, ads and App Store declarations — unverified

- **Complete in source only:** `ios-project/ios-project/Info.plist` contains AdMob application ID placeholders and a `SKAdNetworkItems` entry; `docs/ads-config.md` describes Debug sample IDs and Release production IDs.
- **Unverified:** Consent and tracking choices, App Tracking Transparency applicability, App Store privacy answers, privacy policy, age rating and production ad behaviour.
- **Verify:** Audit actual data flows and SDK behaviour in a Release-configured build, implement any required consent/permission flow, and match App Store Connect answers and the public privacy policy to observed behaviour.

### 7. Lifecycle and device testing — unverified

- **Complete in source only:** `game.cpp` handles SDL window focus loss/gain and audio suspension/resumption. The inspected `AppDelegate.m` and `SceneDelegate.m` do not provide test evidence for scene restoration.
- **Unverified:** Backgrounding, foregrounding, interruptions, calls, audio route changes, ad return, memory pressure, rendering context recovery and saved progress on supported iPhones/iPads.
- **Verify:** Run a signed device build through these cases, including termination/relaunch; confirm rendering, sound, controls and progress recover without crashes.

### 8. TestFlight installation and testing — unverified

- **Complete per Xcode:** The signed archive upload succeeded on 22 November 2026.
- **Unverified:** Processing, internal/external tester access, installation, feedback and crash review.
- **Verify:** Confirm processing in App Store Connect, install from TestFlight on supported devices, complete a test matrix and resolve reported crashes and review issues.

### 9. App Store release readiness — unverified

- **Unverified:** Final metadata, screenshots, age rating, accessibility checks, export compliance, in-app purchase/ad disclosures where applicable, and App Review acceptance.
- **Verify:** Complete and review the App Store Connect record, validate the exact submitted build and its privacy report, then confirm review acceptance before marking this complete.
