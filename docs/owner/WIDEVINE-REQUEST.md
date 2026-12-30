# Widevine request (widevine.com contact form, inquiry type: General Questions)

Name: Nishanth S
Email: hello@orbverse.in
Company: Independent developer (Orbverse)
Job title: Developer
Country: India
Website: https://orbverse.in
Subject: Widevine CDM licence and VMP signing for Orbverse, a new Chromium-based desktop browser

Message:

Hello Widevine team,

My name is Nishanth S, and I am an independent developer in India building Orbverse, a privacy-focused desktop web browser for Windows 10 and 11 (x64). I would like to apply for a Widevine licence and a VMP signing certificate, so that Orbverse users can watch protected content from streaming services in full quality.

About Orbverse:
- A fork of Chromium (based on ungoogled-chromium, currently Chromium 159.0.8154.112), built from source in a public CI pipeline.
- Focused on speed, privacy and security: a built-in ad and tracker blocker, fingerprinting protection, secure DNS by default, and Chromium's full multi-process sandbox, which is kept unchanged.
- It will be distributed through the Microsoft Store as an MSIX package, and will follow upstream Chromium security releases.
- Current stage: pre-launch. The first builds are in testing, and a public release is planned after testing.

What I am requesting:
1. A Widevine CDM licence agreement for Orbverse on Windows x64.
2. A VMP (Verified Media Path) signing certificate, so that I can sign the Orbverse browser binaries (chrome.exe and chrome.dll) and meet the requirements of streaming services that need VMP.

How Widevine is handled today:
- The Widevine CDM is never bundled or redistributed with Orbverse (bundle_widevine_cdm=false). It is downloaded on the user's device only through Chromium's standard component updater, from Google's servers.
- CDM host verification (enable_cdm_host_verification) is currently off. It will be turned on, and VMP signing added to the release pipeline, as soon as a certificate is issued.
- Protected-content playback is on by default, and users can turn it off in Settings > Site settings > Protected content.
- No changes are made to Chromium's media pipeline, the CDM interface or the sandbox around the CDM.

I am an individual developer, not yet registered as a company. If a registered business is required for the agreement, please let me know and I will register one. I would also be grateful for information on the requirements, the agreement, any fees, the technical review process and the next steps.

Thank you for your time.

Kind regards,
Nishanth S
Developer, Orbverse
hello@orbverse.in
