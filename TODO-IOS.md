# iOS release readiness

**Completion: 44% (4 of 9 checklist items verified complete).** Count only checked top-level items; incomplete, failed and unverified items count as zero. TestFlight build 2 crashed on first launch. Version 1.0, build 3 fixes the identified Jolt configuration mismatch, ran on the connected iPhone, and is the sole build in the Internal Testing group. Installation of build 3 through TestFlight remains unverified.

## Checklist

- [x] Xcode and iOS SDK release build — **complete locally**
- [x] ARM64 device build output — **complete for Release archive**
- [x] SDL2 static integration — **complete for Release archive**
- [x] Distribution signing, archive and upload — **complete per Xcode**
- [ ] App and SDK privacy manifests — **unverified**
- [ ] Privacy, ads and App Store declarations — **unverified**
- [ ] Lifecycle and device testing — **build 3 launch verified; remaining cases unverified**
- [ ] TestFlight installation and testing — **build 3 available; TestFlight install unverified**
- [ ] App Store release readiness — **unverified**

## Detailed items and verification criteria

### 1. Xcode and iOS SDK release build — complete locally

- **Complete:** Xcode 26.2 produced a successful `Release` archive for `generic/platform=iOS` on 29 November 2026 at `build/ios/AngelBall-build3.xcarchive`. The project uses the iPhoneOS SDK and an iOS 13.0 deployment target.
- **Complete:** App Store Connect finished processing build 3 and lists it as Testing in the Internal Testing group.
- **Warning:** The upload reported that, starting in April 2027, Apple will require the iOS 27 SDK or later and a minimum iOS deployment target of 15.0 for uploads or submissions.
- **Verify:** Check the uploaded build's processing status and warnings in App Store Connect, then repeat the archive with the submission-time Xcode if required.

### 2. ARM64 device output — complete for Release archive

- **Complete:** `lipo -info` reports `arm64` for the archived `Angel Ball.app/Angel Ball` executable. `Makefile.ios` sets `CMAKE_OSX_ARCHITECTURES=arm64` for SDL2 and Jolt.
- **Complete locally:** Build 3 installed directly through Xcode's device tools on an iPhone 14 Pro Max running iOS 27.2.1, launched and reached the game screen.
- **Unverified:** Installation and behaviour of the uploaded build through TestFlight.
- **Verify:** Install it through TestFlight, launch it and check gameplay and ads on device.

### 3. SDL2 integration — complete for Release archive

- **Complete:** `Makefile.ios` builds SDL2 as a static iOS library; the Xcode project links `-lSDL2` and `-lSDL2main`, and the Release archive linked successfully after ImGui was removed.
- **Unverified:** SDL2 lifecycle behaviour in the uploaded build.
- **Verify:** Install through TestFlight and test launch, controls, audio, backgrounding and foregrounding.

### 4. Distribution signing, archive and upload — complete per Xcode

- **Complete:** The project uses automatic signing with team `5ZNBB58RYW` and bundle ID `dev.luke10x.angelball`. `xcodebuild archive` succeeded for version 1.0, build 3; `xcodebuild -exportArchive` with App Store Connect upload destination reported `Uploaded ios-project` and `EXPORT SUCCEEDED` on 29 November 2026. App Store Connect lists build 3 as Testing in the Internal Testing group. Build 2 was removed from that group.
- **Unverified:** Installation of build 3 through TestFlight and Apple's final public release validation. The archive's signing identity was Apple Development; Xcode handled export/upload signing automatically.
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

### 7. Lifecycle and device testing — build 3 launch verified; other cases unverified

- **Complete in source only:** `game.cpp` handles SDL window focus loss/gain and audio suspension/resumption. The inspected `AppDelegate.m` and `SceneDelegate.m` do not provide test evidence for scene restoration.
- **Failed in build 2:** Three device crash reports showed `SIGABRT` in `JPH::RegisterTypesInternal` during `Physics::physics_init`. The prebuilt Jolt library enabled `JPH_PROFILE_ENABLED`, `JPH_DEBUG_RENDERER`, `JPH_ENABLE_ASSERTS` and `JPH_OBJECT_STREAM`, while the Xcode Release target lacked those definitions. Jolt intentionally aborted on the mismatched feature ID.
- **Complete in build 3:** Added the matching Release definitions. Build 3 launched on the connected iPhone and reached the game screen; the tester confirmed it was interactive. The process remained running through startup.
- **Observed later:** When the app moved to the background, the device console reported repeated Metal command-buffer errors for GPU work submitted in the background, followed by signal 9. Investigate whether the render loop pauses promptly on backgrounding; this did not occur during the initial launch test.
- **Unverified:** Backgrounding, foregrounding, interruptions, calls, audio route changes, ad return, memory pressure, rendering context recovery and saved progress on supported iPhones/iPads.
- **Verify:** Run a signed device build through these cases, including termination/relaunch; confirm rendering, sound, controls and progress recover without crashes.

### 8. TestFlight installation and testing — build 3 available; installation unverified

- **Complete:** The signed version 1.0, build 3 archive upload succeeded on 29 November 2026. App Store Connect finished processing it and the Internal Testing group contains only build 3 and one invited account-holder tester. The locally installed build 3 passed the initial launch test on device.
- **Failed in build 2:** The tester installed and launched build 2 through TestFlight; it closed immediately. The crash was symbolicated and fixed in build 3.
- **Unverified:** Build 3 installation through TestFlight, feedback and a full device test.
- **Verify:** Install build 3 through TestFlight on supported devices, complete a test matrix and resolve reported crashes and review issues.

### 9. App Store release readiness — unverified

- **Unverified:** Final metadata, screenshots, age rating, accessibility checks, export compliance, in-app purchase/ad disclosures where applicable, and App Review acceptance.
- **Verify:** Complete and review the App Store Connect record, validate the exact submitted build and its privacy report, then confirm review acceptance before marking this complete.
