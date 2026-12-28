# Orbverse: optional accounts and end-to-end encrypted sync (plan)

> Status: plan, v1 (2026-12-28). Nothing here is built. This document changes decision **D7** in `docs/PLAN.md` ("no accounts, local profiles only") into "**optional** accounts, local profiles kept". It needs the owner's approval before any code lands (§15).
> Base: ungoogled-chromium `159.0.8154.112-1` on Chromium `159.0.8154.112`, Windows 10/11 x64, MSIX through the Microsoft Store, built only in GitHub Actions.
> Notation: **[V]** = checked during planning against the real source (Chromium file fetched from `raw.githubusercontent.com/chromium/chromium/159.0.8154.112/<path>`, the pinned ungoogled patch set in `ungoogled-chromium/`, `brave/go-sync` or `brave/brave-core` at their default branch, or the Cloudflare docs on 2026-12-28). **[U]** = unverified; check it in the first patch or task that touches it.
> Related plans: `docs/PLAN.md` (decision log), `docs/WORKSPACES-PROFILES-PLAN.md` (local profiles, `workspaces.json`), `docs/SECURITY-SPEED-PLAN.md` (threat model, DPAPI-only), `docs/DESIGN.md` (tokens, components), `docs/BUILD.md` (`src-overlay/`, patch lanes, command-id ranges), `docs/PACKAGING.md` (MSIX).

---

## Contents

0. Executive summary and recommendation
1. Requirements and decisions
2. Threat model
3. Architecture
4. Cryptography specification
5. Sync engine decision (reuse Chromium sync vs custom)
6. Server design (Cloudflare free tier)
7. Client integration (Chromium files and classes)
8. UX flows and screens
9. Data types
10. Capacity and cost
11. Privacy and legal
12. Licensing
13. Testing, observability, rollout
14. Risks
15. Milestones and patch breakdown
16. Open questions for the owner
17. Sources

---

## 0. Executive summary and recommendation

**Recommendation: reuse Chromium's own sync engine, point it at a small Orbverse sync server on Cloudflare Workers + Durable Objects, and encrypt everything on the PC with Chromium's "custom passphrase" encryption, fed by a random account key that the user never has to type.**

What the user gets:

- Orbverse works fully without an account (today's local profiles stay). Signing in only adds sync, per profile, and later paid features.
- Sign in with a **passkey** (Windows Hello, a phone, or a security key), **Google**, **Microsoft**, or an **email code**. No Orbverse password exists.
- Bookmarks, passwords, open tabs and "send tab", history, reading list, settings, search engines, themes, extension list and extension settings, saved tab groups, and (later) workspaces, ad-blocker allowed sites and Protections exceptions sync between the user's Orbverse PCs.
- Everything is encrypted on the PC before upload. The server stores only scrambled data. **Orbverse (and anyone who breaks into the server) cannot read it.**
- A new PC unlocks the data in one of three ways: a passkey with the PRF extension (automatic), approval from an existing PC (compare a 6-digit code), or the **recovery code** shown once at sign-up.

How it is built:

| Layer | Choice | Why |
|---|---|---|
| Sync engine | Chromium `components/sync` (unchanged engine, data-type bridges, conflict handling) [V present in 159 + ungoogled] | Same engine Chrome, Edge, Brave, Vivaldi and Opera use. Every data type, offline edits, conflict resolution and tombstones come for free. A custom engine would take many months and still be worse. |
| Encryption | Chromium **Nigori custom passphrase** (scrypt → AES-128-CBC + HMAC-SHA256, encrypt-then-MAC) [V `components/sync/model/crypto/nigori.cc`], passphrase = HKDF of a random 256-bit **Account Root Key (ARK)** | Already encrypts every encryptable type client-side; the server cannot decrypt. We only add key management around it. |
| Key management | ARK wrapped by: passkey PRF (optional), recovery code (always), device-to-device HPKE transfer (approval); stored as opaque envelopes on the server | Best UX-vs-security balance (Apple ADP / Bitwarden-PRF style): no password to remember, still zero-knowledge. |
| Auth | Own OAuth-style token service: short-lived EdDSA access token + rotating refresh token, refresh bound to a TPM-backed device key (`crypto::UnexportableKeyProvider`) [V header], stored DPAPI-encrypted | Phishing-resistant, theft-resistant within what a per-user MSIX allows (no App-Bound Encryption, see SECURITY-SPEED-PLAN §13.1). |
| Server | One Cloudflare Worker (TypeScript, Hono), one **SQLite Durable Object per account** for sync data + push, **D1** for the global directory (credentials, devices, tokens) | All on the Workers Free plan. Durable Objects with SQLite are free-plan eligible [V]. Strong per-account consistency, which the sync protocol needs. |
| Sign-in UI | Native `orbverse://account` WebUI (our design), WebAuthn run inside that WebUI with RP ID `orbverse.in` (one small delegate patch) [V hook exists]; Google/Microsoft/email in a sign-in tab on `accounts.orbverse.in`, completed by an intercepted redirect + PKCE | No server-supplied JavaScript ever touches keys, so a compromised server cannot steal them. |

**Capacity at ₹0** (§10): roughly **800–1,600 daily active users / about 3,000 registered accounts** with history sync off by default (the range depends on whether D1 and Durable Objects share one write pool [U]), and about **200–600 DAU with history on**. The binding limit is **100,000 rows written per day** (D1/Durable Object SQLite) and **100,000 Worker requests per day**, then 5 GB storage. **Email codes cannot be sent at ₹0 through Cloudflare** (free plan sends only to verified addresses [V]); use Brevo's free tier (300/day) [U] or Resend's (100/day) [U]. **Sign in with Apple needs the paid Apple Developer Program** [U], so it is not ₹0. The first cost cliff is the **Workers Paid plan at US$5/month (~₹450)**, which lifts capacity to tens of thousands of users (§10.4).

**Effort**: about **10–14 engineer-weeks** to a private beta with passkey + Google/Microsoft sign-in, recovery code, device approval and the native Chromium types (M-A0…M-A4), plus **4–6 weeks** for hardening (keyed tag hashes, padding, push) and Orbverse-specific types (workspaces, ad blocker). The Chromium side is **~22 patches + new files**; compile risk is moderate because the sync code changes every release (§14).

**Biggest risks**: (1) upstream churn in sync/sign-in code (Chrome is removing "Sync-the-feature" in favour of transport mode) makes our auth patches rebase-heavy; (2) metadata leaks inherent in Chromium sync (unkeyed client-tag hashes reveal e.g. saved-password sites to a server attacker by dictionary guessing) until hardening H2 lands; (3) the free-tier write budget; (4) users losing every device and the recovery code (data is then unrecoverable by design).

---

## 1. Requirements and decisions

### 1.1 Requirements (from the owner)

1. Optional: Orbverse is fully usable without an account; sign-in adds sync (and future paid features). Per-profile binding.
2. Sign-in like Perplexity Comet: passkeys first-class, email magic link/code, Google/Microsoft/Apple.
3. End-to-end encrypted, zero-knowledge server.
4. Hosted at ₹0 on Cloudflare's free tier, with a clear path when limits are hit.
5. Best-in-class: conflict handling, all data types, design-language UI, honest privacy.

### 1.2 Decisions this plan proposes

| # | Decision | Section |
|---|---|---|
| A-1 | Change PLAN D7: accounts are **optional and off by default**; local profiles stay; each profile may bind to at most one account; an account may bind to at most one profile per PC. | §1, §7.9 |
| A-2 | Reuse Chromium's sync engine; replace only authentication (`SyncAuthManager` subclass), the server URL, invalidations, and key provisioning. | §5 |
| A-3 | E2EE via Nigori custom passphrase derived from a random ARK; ARK never leaves a device unwrapped. Server never receives keystore keys and rejects any non-custom-passphrase Nigori. | §4 |
| A-4 | No account password. Sign-in = passkey, Google, Microsoft, or email code. Apple deferred (paid developer account). | §4.6, §8 |
| A-5 | Unlock on a new device = passkey PRF, device approval with a 6-digit comparison code, or recovery code. Without any of them: "Start over" erases the server copy. | §4.5, §8 |
| A-6 | Server = Cloudflare Worker + SQLite Durable Object per account + D1 directory, TypeScript, written from scratch (clean room) against Chromium's BSD-licensed protos; go-sync (MPL-2.0) used only as a behavioural reference. | §6, §12 |
| A-7 | Sign-in UI = new `chrome://account` WebUI shown as `orbverse://account`; passkeys run in the WebUI (trusted, shipped in the binary); OAuth and email use a sign-in tab on `accounts.orbverse.in` that ends with an intercepted redirect. | §7.4 |
| A-8 | Command ids **55500–55599** for accounts and sync (after speed 55400–55499). | §7.8 |
| A-9 | History sync **off by default** at launch (capacity); offered with a 90-day server window. | §9, §10 |

---

## 2. Threat model

### 2.1 Assets

| Asset | Where it lives |
|---|---|
| Synced data (bookmarks, passwords, history, tabs, …) | Each PC (profile, DPAPI where Chromium encrypts it), server (Nigori-encrypted) |
| Account Root Key (ARK) | Each trusted PC (OSCrypt/DPAPI-encrypted file); server only as AEAD envelopes |
| Recovery code | With the user (paper/file); never stored on the server or PC in plain form |
| Refresh token + device key | PC (refresh token OSCrypt-encrypted; device key in TPM when available, else DPAPI) |
| Account metadata (credential ids, device count, timestamps, entity counts/sizes, IP at request time) | Server (plaintext by necessity) |

### 2.2 Adversaries and outcomes

| Adversary | Can | Cannot | Defences |
|---|---|---|---|
| **Server breach** (database dump, stolen Cloudflare token) | Read metadata (§4.9); copy envelopes and encrypted entities; dictionary-attack unkeyed client-tag hashes until H2 (§4.8) | Decrypt data (ARK 256-bit random; recovery code 160-bit; PRF output 256-bit) | Zero-knowledge design; no password-derived keys to brute-force; keyed tag hashes (H2); padding (H3); minimal metadata; no PII in logs |
| **Malicious or coerced server** (attacker controls code) | Deny service; delete data; replay old entity versions (rollback); withhold updates; serve a fake "device" during approval; change sign-in pages on `accounts.orbverse.in` | Get keys: all key handling is in the signed browser binary, never in server-delivered JS. Fake approval fails the 6-digit comparison. Swapped envelopes fail AEAD (AAD binds account id and envelope id) | §4.5 SAS; §7.4 native WebAuthn; server-side checks are defence in depth only. Rollback protection is **not** provided by Chromium sync (accepted, documented) |
| **Stolen or lost PC** (powered off, disk not encrypted) | With the Windows password: everything the user can see (same as passwords today) | Without the Windows password: DPAPI blobs are useless; TPM key does not leave the machine | Remote "Remove device" (server access cut immediately; optional ARK rotation §4.7); recommend BitLocker/Device Encryption in docs |
| **Malware running as the user** (infostealer) | Read DPAPI-protected ARK, refresh token, all local data (no App-Bound Encryption in a per-user MSIX, SECURITY-SPEED-PLAN §2.2/§13.1) | Reuse a stolen refresh token on another machine when the device key is TPM-bound (DPoP-style proof needed) | TPM-bound refresh (§4.6.4); token family revocation on reuse; honest statement that local malware wins |
| **Phisher** | Relay an email code to sign into the account shell | Phish a passkey (origin-bound to `orbverse.in`); obtain data keys (an email/OAuth sign-in alone grants no keys); phish the recovery code inside Orbverse (it is only ever typed into `orbverse://account`) | Passkeys first; sign-in ≠ unlock; copy "Orbverse never asks for your recovery code on a website" |
| **OAuth provider account takeover** | Sign into the Orbverse account shell; delete synced server data (DoS) | Read data | Destructive actions need re-authentication with the strongest registered method (passkey if present) + 24 h e-mail/device notice (§6.6) |
| **Network attacker** | Observe that a PC talks to `api.orbverse.in`, sizes, timing | Read or alter traffic | TLS 1.3 (Chromium net stack), HSTS on our domain, optional certificate pinning [U, low priority] |
| **Other Windows user on same PC** | — | Read another user's DPAPI data | DPAPI per Windows user |
| **Orbverse insiders / logs** | See metadata | See content or e-mail addresses in logs | Logs carry HMAC'd account ids only; no IPs/e-mails stored (§11.3) |

### 2.3 Explicit non-goals (state in the privacy page and Store listing)

1. Protection from malware running as the user (see SECURITY-SPEED-PLAN §2.2).
2. Rollback/freeze protection against a malicious server.
3. Hiding *that* someone uses Orbverse sync, how much data they have, and when they browse (timing of sync requests).
4. Recovering data after the user loses every trusted PC, every PRF passkey **and** the recovery code. Nobody can, including Orbverse.

---

## 3. Architecture

### 3.1 Diagram

```
 Orbverse PC (per profile)                                   Cloudflare (free plan)
┌───────────────────────────────────────────────┐          ┌────────────────────────────────────────────┐
│ orbverse://account (WebUI, Lit + Mojo)        │          │  Worker "orb-api"  (Hono, TypeScript)       │
│   passkey ceremony (RP ID orbverse.in, PRF)   │──HTTPS──▶│   /v1/auth/*   /v1/account/*   /v1/sync/*  │
│ Sign-in tab → accounts.orbverse.in (OAuth,    │          │   JWT verify (Ed25519, WebCrypto)          │
│   email) → intercepted /native/done redirect  │          │        │                    │              │
│                                               │          │        ▼                    ▼              │
│ OrbAccountService (KeyedService, C++)         │          │  D1 "orb-directory"   Durable Object       │
│   tokens (OSCrypt) · device key (TPM/CNG)     │          │   accounts, creds,     "AccountStore"      │
│   ARK (OSCrypt) · envelopes · approvals       │          │   devices, tokens,     (one per account,   │
│        │ derives Nigori passphrase            │          │   email codes          SQLite)             │
│        ▼                                      │          │                          entities, nigori, │
│ Chromium SyncServiceImpl (unchanged engine)   │          │                          envelopes, birthday│
│   OrbSyncAuthManager (replaces Gaia tokens)   │─protobuf▶│  /v1/sync/command  ──▶   GetUpdates/Commit │
│   Nigori custom passphrase = E2EE             │          │                          hibernating        │
│   DataTypeSyncBridges (bookmarks, passwords…) │◀──WSS────│  /v1/sync/events   ◀──   WebSocket push     │
│   OrbInvalidationsClient (WebSocket)          │          │                                            │
└───────────────────────────────────────────────┘          │  Email: Brevo/Resend free API (external)   │
                                                           │  OAuth: Google, Microsoft (confidential    │
                                                           │         client, secrets in Worker secrets) │
                                                           └────────────────────────────────────────────┘
```

### 3.2 Mermaid (same, for rendering)

```mermaid
flowchart LR
  subgraph PC[Orbverse profile]
    UI[orbverse://account WebUI] --> AS[OrbAccountService]
    TAB[Sign-in tab accounts.orbverse.in] -- intercepted redirect + PKCE --> AS
    AS -- passphrase from ARK --> SS[SyncServiceImpl + Nigori]
    AS -- access token --> AM[OrbSyncAuthManager]
    AM --> SS
    INV[OrbInvalidationsClient] -- refresh nudge --> SS
  end
  subgraph CF[Cloudflare free plan]
    W[Worker orb-api]
    D1[(D1 orb-directory)]
    DO[(AccountStore DO, SQLite)]
  end
  AS -- /v1/auth, /v1/account --> W
  SS -- /v1/sync/command protobuf --> W
  INV -- /v1/sync/events WebSocket --> W
  W --> D1
  W --> DO
  W -- email --> BREVO[Brevo / Resend free]
  W -- OIDC --> IDP[Google / Microsoft]
```

### 3.3 Request paths

- **Sync**: Chromium posts a `ClientToServerMessage` protobuf to `https://api.orbverse.in/v1/sync/command/?client=…&client_id=<cache_guid>` with `Authorization: Bearer <access token>` (header set in `components/sync/engine/net/sync_server_connection_manager.cc` [V]; exact path suffix `/command/` [U], go-sync serves `/v2/command/` [V]). The Worker verifies the JWT (no storage read), then forwards the raw body to `AccountStore(idFromName(account_id))`, which checks the device is not revoked, applies the operation in one SQLite transaction and returns a `ClientToServerResponse`.
- **Push**: each running profile keeps one WebSocket to its `AccountStore`, accepted with the hibernation API (no duration billed while idle [V DO pricing FAQ]). After a commit, the DO sends `{"t":"inv","types":[…],"v":<version>}` to other devices' sockets; the client calls `SyncService::TriggerRefresh(types)`.
- **Account/auth**: JSON over HTTPS; writes go to D1 (directory) and the account's DO (envelopes, approvals).

---

## 4. Cryptography specification

### 4.1 Designs compared

| Design | How keys are protected | UX on a new device | Server breach exposure | Verdict for Orbverse |
|---|---|---|---|---|
| **1Password** (Secret Key + master password, 2SKD, SRP) | Account key derived from password + 128-bit Secret Key | Enter Secret Key (Emergency Kit) + password | Very low (Secret Key defeats offline guessing) | Strong but two secrets to manage; heavy for a browser |
| **Bitwarden** (master password → PBKDF2/Argon2 → wraps symmetric key; passkey-PRF unlock; device approval for SSO) | Password-derived KEK; optional PRF and trusted-device approval | Password, or passkey with PRF, or approve from device | Offline guessing of weak master passwords | Best ideas (PRF, device approval) adopted; the password part dropped |
| **Apple iCloud Keychain / Advanced Data Protection** | Device keys in a trust circle; recovery key or recovery contact; HSM escrow (non-ADP) | Approve with device passcode of another device | None for ADP content | Model of choice: device trust + recovery key, no password |
| **Firefox Sync** (onepw: PBKDF2 client-stretch → server scrypt → kB unwrap) | Password-derived kB | Password only (+ e-mail verify) | Offline guessing of weak passwords after breach | Rejected: password-only, password reset = data loss |
| **Chrome custom passphrase** | Passphrase → scrypt(N=8192,r=8,p=11) → Nigori keys [V `nigori.cc`] | Type passphrase | Offline guessing of the passphrase | Engine reused; we feed it a 256-bit random secret, so guessing is impossible |
| **Chrome trusted vault (GPM PIN / screen lock)** | Keys escrowed in Google's enclave/HSMs | Screen lock / PIN | Depends on Google HSMs | Needs HSM infrastructure; not ₹0 |
| **Brave Sync v2** (24-word sync chain code → ed25519 auth + Nigori custom passphrase) [V `brave_sync_auth_manager.cc`] | Code = key; no account | Type/scan sync code | None (code is high-entropy) | Proves the Chromium-engine + custom-passphrase route works at scale; we add real accounts and friendlier unlock |
| **Passkey PRF-derived key** (WebAuthn `prf` / CTAP `hmac-secret`) | 32-byte secret per credential, evaluated by the authenticator | One biometric prompt, unlocks automatically | None | Adopted as optional wrapper; Windows Hello PRF only on Windows 11 24H2/25H2 with the Feb-2026 update and Chromium ≥147 [U: Corbado, Bitwarden community]; phones via hybrid (iCloud Keychain, Google Password Manager) [U] |

**Chosen model**: per-account random **ARK**; wrapped by (a) a **recovery code** envelope (always), (b) **passkey PRF** envelopes (when the authenticator supports PRF), (c) **device envelopes** (HPKE to each trusted device's key, used for approval and key rotation). No password. A passkey user who signs in on a new PC with a PRF-capable synced passkey never sees a key prompt.

### 4.2 Primitives (all from BoringSSL inside Chromium; nothing new to vendor)

| Purpose | Algorithm | Chromium API |
|---|---|---|
| Random | CSPRNG | `crypto::RandBytes` |
| Key derivation | HKDF-SHA-256 (RFC 5869) | `crypto::HkdfSha256` [U exact name] |
| Envelope AEAD | **XChaCha20-Poly1305** (24-byte random nonce) via BoringSSL `EVP_aead_xchacha20_poly1305` [U availability in Chromium's BoringSSL build]; fallback **AES-256-GCM-SIV** via `crypto::Aead(AES_256_GCM_SIV)` [V enum in `crypto/aead.h`] | BoringSSL EVP_AEAD |
| Device transfer | **HPKE** RFC 9180, mode base, `DHKEM(X25519, HKDF-SHA256)`, `HKDF-SHA256`, `ChaCha20Poly1305` | BoringSSL `EVP_HPKE_*` [U header path in Chromium] |
| Device certification | Ed25519 | BoringSSL `ED25519_sign/verify` |
| Device auth key | ECDSA P-256 in TPM 2.0 (`crypto::GetUnexportableKeyProvider`, `ECDSA_SHA256`) [V `crypto/unexportable_key.h`]; software ECDSA P-256 DPAPI-wrapped fallback | `crypto::UnexportableSigningKey` |
| Sync data | Nigori: scrypt(N=8192, r=8, p=11) → 16-byte AES key + 16-byte HMAC key; AES-128-CBC (random IV) then HMAC-SHA256 over ciphertext [V `components/sync/model/crypto/nigori.cc`, `key_derivation_params.cc`] | unchanged |
| Local at-rest | OSCrypt Async (AES-256-GCM key wrapped by DPAPI) [V SECURITY-SPEED-PLAN §13.1] | `os_crypt_async::Encryptor` |

AES-128 in Nigori is a 128-bit security level and encrypt-then-MAC; it is sound. Upgrading Nigori to AES-256-GCM would change the wire format for every type and is **not** planned (§16 Q8).

### 4.3 Key hierarchy

```
ARK  (32 random bytes, generated on the first device, version ark_v = 1, 2, …)
 ├─ P_nigori = base64url( HKDF(ARK, salt="", info="orbverse:v1:nigori-passphrase", L=32) )
 │     └─ Chromium custom passphrase → scrypt (salt in Nigori node) → Nigori keybag
 │           └─ encrypts every encryptable data type (EntitySpecifics.encrypted)
 ├─ K_tag   = HKDF(ARK, info="orbverse:v1:client-tag-hmac", 32)   (H2: keyed client-tag hashes)
 ├─ K_meta  = HKDF(ARK, info="orbverse:v1:account-metadata", 32)  (AEAD for device names, profile name/avatar,
 │                                                                  account-level Orbverse blobs)
 ├─ K_sig   = Ed25519 seed = HKDF(ARK, info="orbverse:v1:device-cert", 32)
 │     └─ signs each trusted device's HPKE public key (device certificate)
 └─ (future) K_share, K_files … always new HKDF info labels, never reuse
Wrapping keys (KEKs) for ARK envelopes
 ├─ KEK_rc   = HKDF(recovery_secret (20 bytes), salt=account_id, info="orbverse:v1:kek:recovery", 32)
 ├─ KEK_prf  = HKDF(prf_output (32 bytes), salt=prf_salt (32 random bytes, per credential),
 │                  info="orbverse:v1:kek:prf", 32)
 └─ device envelope = HPKE.Seal(pk_device, info="orbverse:v1:device-envelope|"+account_id+"|"+device_id,
                                aad=env_header, pt=ARK)
```

Rules: one HKDF label per purpose; labels carry a version; every key is 32 bytes; no key is ever used with two algorithms.

### 4.4 Envelope format (stored by the server as opaque bytes)

```
envelope_v1 = {
  "v": 1,
  "id": "<16 random bytes, base64url>",
  "kind": "recovery" | "prf" | "device",
  "ark_v": <int>,
  "cred_id": "<WebAuthn credential id>"   // prf only
  "prf_salt": "<32 bytes>",               // prf only
  "device_id": "<uuid>",                  // device only
  "nonce": "<24 bytes>",                  // AEAD kinds
  "ct": "<AEAD ciphertext of ARK || tag>"  // or HPKE enc || ct for device
}
AAD = "orbverse:v1:env|" + account_id + "|" + id + "|" + kind + "|" + ark_v
```

Nonces: XChaCha20 random 24-byte nonces (no counter state; collision probability negligible). AES-GCM-SIV fallback is nonce-misuse resistant. Envelopes are re-created, never edited in place.

### 4.5 Unlock paths

1. **PRF passkey** (automatic). At registration and at every sign-in the WebUI requests `extensions: { prf: { eval: { first: prf_salt } } }` (registration: `prf: {}` then a second `get()` if `enabled` but no result [U authenticator behaviour]). If the authenticator returns `results.first`, the browser derives `KEK_prf`, opens the matching envelope, and the PC is unlocked. PRF output never leaves the browser process (§7.4).
2. **Device approval** (Apple-style). New PC N generates an HPKE key pair `(sk_N, pk_N)` and posts `pk_N` to `/v1/account/devices/approvals`. Existing PC E receives a push and shows the approval card. Both screens show a 6-digit **comparison code** `SAS = first 20 bits of SHA-256("orbverse:v1:sas"||account_id||pk_N||request_id||nonce_E)` (nonce_E committed by E before reveal, so the server cannot grind codes) [design adapted from Signal/Matrix SAS]. The user confirms the codes match and clicks **Allow** on E. E then seals ARK to `pk_N` (HPKE), signs `pk_N` with `K_sig` (device certificate), and uploads both. N opens the envelope, verifies its certificate, done. Expiry: 10 minutes; one approval per request id; E must be unlocked and recently used (< 30 days).
3. **Recovery code**. Format: 160 random bits → 32 Crockford base32 characters + 4-character checksum, shown as `ORBV-XXXX-XXXX-XXXX-XXXX-XXXX-XXXX-XXXX-XXXX` (Geist Mono). Typed only into `orbverse://account`. No slow KDF is needed: 160 bits of entropy defeats offline guessing; online attempts are rate-limited anyway (the envelope is fetched only after sign-in, 10 fetches per hour).
4. **None of the above**: "Start over" → `POST /v1/sync/reset` (new store birthday, all entities and envelopes deleted), new ARK, the PC uploads its local data as the new truth.

### 4.6 Authentication and tokens

#### 4.6.1 Identities

| Method | Server stores | Notes |
|---|---|---|
| Passkey | credential id, COSE public key, sign count, transports, backup-eligible/backup-state flags, `prf_capable`, AAGUID (for the device-name hint only) | RP ID `orbverse.in`; `residentKey: required`, `userVerification: required`, `attestation: none`; user handle = 32 random bytes (not the account id) |
| Google (OIDC) | `iss` + `sub`; e-mail only if the user agrees to "use this e-mail for account messages" | Confidential web client; `openid email` scope; PKCE + `nonce` + `state` |
| Microsoft (OIDC) | `iss` (tenant-specific) + `sub` (+`tid`) | `common` endpoint; same flow |
| Email code | SHA-256(lower(email)) as lookup key + e-mail encrypted with a server key (needed to send codes) | 6-digit code, 10 min, 5 attempts, stored as HMAC(code) |
| Apple | deferred (needs a US$99/year Apple Developer Program membership) [U pricing] | §16 Q3 |

#### 4.6.2 Token types

| Token | Format | Lifetime | Storage on PC |
|---|---|---|---|
| Access token | JWT, `alg: EdDSA` (Ed25519), claims `iss, aud="orb-sync", sub=account_id, did=device_id, fam=token_family_id, iat, exp, auth_time, amr` | 10 minutes | memory only |
| Refresh token | 32 random bytes, base64url; server stores SHA-256 | rotated on every use; family expires after 90 days inactivity | `<profile>/Orbverse/account.bin`, OSCrypt-encrypted |
| Device key | ECDSA P-256, TPM 2.0 when available | until sign-out | TPM (wrapped blob in `account.bin`), else DPAPI |
| Sign-in ticket | 32 random bytes, one use, 2 minutes, bound to the PKCE `code_challenge` | — | never stored |

#### 4.6.3 Token endpoint

`POST /v1/auth/token` with `grant_type=authorization_code` (ticket + `code_verifier` + device public key JWK + device name ciphertext) or `grant_type=refresh_token`. Every call carries a **DPoP proof** (RFC 9449 style JWT signed by the device key over `htm`, `htu`, `iat`, `jti`, server nonce) so a stolen refresh token cannot be used without the device key. Access tokens are plain bearer tokens (signing every sync request with a TPM key would cost 50–200 ms each [U]).

#### 4.6.4 Rotation, reuse detection, revocation

- Refresh rotation: the old token is marked used; presenting a used token revokes the **whole family** and pushes "signed out" to the device; the user must sign in again.
- Device revocation: D1 `devices.revoked_at` set + family revoked; the `AccountStore` keeps a revoked-device set and rejects sync requests from that `did` immediately (not waiting for access-token expiry).
- Recent-auth gate: `auth_time` < 5 minutes for adding/removing credentials, creating recovery envelopes, reset, delete.

### 4.7 Key rotation

| Event | What rotates | How |
|---|---|---|
| New recovery code requested | recovery envelope | New code, new envelope, old envelope deleted (server-side delete is a request; old code still opens old copies an attacker may hold → offer ARK rotation too) |
| Passkey removed | its PRF envelope | Deleted |
| Device removed, "it was lost or stolen" ticked (default on for "lost") | **ARK** | §4.7.1 |
| Suspected server compromise / user request "Change encryption key" | ARK | §4.7.1 |

#### 4.7.1 ARK rotation ("re-key")

Chromium cannot change a custom passphrase in place; it needs a sync reset. The leader PC: (1) pauses sync and makes sure all local data is present (`GetDownloadStatusFor` = up to date); (2) generates ARK′ (`ark_v+1`); (3) `POST /v1/sync/reset` (new birthday, entities deleted); (4) uploads the new initial Nigori (§5.4) and new envelopes: recovery (new code shown), PRF (re-evaluated for registered passkeys the user taps), device envelopes for every remaining trusted device whose certificate verifies under the old `K_sig` and is not in the revoked list; (5) restarts sync; Chromium re-uploads everything. Other trusted PCs get `NOT_MY_BIRTHDAY`, reset their sync metadata, find their device envelope for `ark_v+1`, and continue. A removed PC has no envelope for ARK′.

### 4.8 Client-tag hashes (metadata hardening H2)

Chromium hashes client tags with **unkeyed** `Base64(SHA1(type-prefix || tag))` [V `components/sync/base/client_tag_hash.cc`]. For some types the tag is guessable: passwords (origin|username…), autocomplete (field name|value), reading list (URL), extensions (extension id), preferences (pref name). A server attacker can confirm guesses ("does this user have a saved password for bank.example with username x?"). **H2** fixes this:

- Outgoing (commit contribution): replace `client_tag_hash` with `Base64(HMAC-SHA256(K_tag, type || original_hash))[0..27]`.
- Incoming (`ClientTagBasedDataTypeProcessor` update path): when the bridge supports `GetClientTag()`, recompute the local hash from the decrypted specifics and ignore the server field (the processor already verifies tag consistency this way [U exact function]).
- Per profile, because `K_tag` is per account; the patch therefore lives in the per-engine processor/commit code, not in the static `ClientTagHash::FromUnhashed` (which is global and used by every profile).
- Until H2 ships, the types listed above are marked "beta" in the sync settings with a footnote, or kept off (§16 Q6).

### 4.9 Metadata the server still sees (and minimisation)

| Metadata | Seen | Minimisation |
|---|---|---|
| Entity count per type, sizes, create/modify times, versions | yes | Padding (H3): append an unknown protobuf field (number 9999, bytes) to `EntitySpecifics` before Nigori encryption so the ciphertext lands in buckets (≤ 256 B: 256; then powers of 2 to 16 KB; then 16 KB multiples) [U: unknown-field round-trip in every bridge]. Times: none (needed for sync). |
| Bookmark tree shape (parent ids, positions) | yes | Accepted (Chrome and Brave have the same) |
| `non_unique_name` | no (Chromium sets `"encrypted"` for encrypted entities) [U still true in 159] | — |
| DeviceInfo (never encrypted [V `data_type.cc`]: client name = computer name, manufacturer, model, OS, Chrome version) | yes today | **H1**: send `client_name = "Orbverse on Windows"`, empty manufacturer/model/hardware class; the real friendly name lives in an AEAD blob under `K_meta` |
| PRIORITY_PREFERENCES (never encrypted) | yes | Not registered (disabled) |
| HISTORY_DELETE_DIRECTIVES (never encrypted, contains URLs) | yes | Policy flipped to "encrypted if custom passphrase" (server never needs to read them) [U behaviour] |
| IP address, request timing | yes (Cloudflare edge) | Not stored; logs hold no IP |
| E-mail | only for email-code users, encrypted at rest | Optional for passkey/OAuth users |

### 4.10 Server-side guards (defence in depth, not trust)

The server parses each committed `EntitySpecifics` and rejects: (1) any allowlisted encryptable type whose specifics has a field set other than `encrypted`; (2) any Nigori whose `passphrase_type` ≠ `CUSTOM_PASSPHRASE`; (3) any type not on the allowlist (§9). This catches client bugs that would upload plaintext.

---

## 5. Sync engine decision

### 5.1 What exists in Chromium 159 + ungoogled [V]

- `components/sync/**` is compiled and not removed by ungoogled. The relevant ungoogled patches are `disable-gaia.patch` (empties `GaiaAuthFetcher::CreateAndStartGaiaFetch`), `disable-gcm.patch` (GCM client/driver, i.e. FCM push), `remove-unused-preferences-fields.patch` (drops sync checks in sign-in, picker, app menu and clear-data code), `remove-uneeded-ui.patch` (removes "Tabs from other devices" from the history page, sync promos) and domain substitution (rewrites Google hostnames). `flags.gn` sets empty Google API keys; `SyncServiceFactory` has no API-key gate [V `chrome/browser/sync/sync_service_factory.cc`].
- `--sync-url` switch (`kSyncServiceURL = "sync-url"`) overrides the server [V `components/sync/base/command_line_switches.h`, `sync_util.cc`]. `--disable-sync` exists.
- `SyncServiceImpl` needs a sync account from `SyncAuthManager::DetermineAccountToUse(IdentityManager*)` and an OAuth access token from `IdentityManager` [V `sync_auth_manager.cc`, `sync_service_impl.cc`]. Neither method is virtual today [V header].
- **Brave proves the route**: `BraveSyncAuthManager` subclasses `SyncAuthManager`, overrides `DetermineAccountToUse` (synthetic account from a public key) and `RequestAccessTokenNow` (self-made signed token), and points the engine at go-sync [V `brave-core/components/sync/service/brave_sync_auth_manager.cc`]. Vivaldi, Opera and Edge also run the Chromium engine against their own servers with their own accounts [U public statements].
- Local sync backend (`--enable-local-sync-backend`, `LoopbackServer` writing `profile.pb`) exists for roaming profiles [V `sync_service_factory.cc` lines ~443–465]. Rejected as a cloud solution: one file, one writer.
- Encryption policy per type [V `components/sync/base/data_type.cc`]: most user types are "encrypted if custom passphrase set"; PASSWORDS always; **HISTORY, DEVICE_INFO, PRIORITY_PREFERENCES, HISTORY_DELETE_DIRECTIVES, CONTACT_INFO, SHARING_MESSAGE and several Google-only types are never encrypted**. `HistoryDataTypeController::GetPreconditionState` stops HISTORY when encrypt-everything is on [V `components/history/core/browser/sync/history_data_type_controller.cc`].
- **Nigori initial sync requires keystore keys** when the server's Nigori is uninitialized (`kNigoriMissingKeystoreKeysDuringInitialSync`) but accepts an already-initialized custom-passphrase Nigori directly [V `components/sync/nigori/nigori_sync_bridge_impl.cc` ~lines 605–633].
- Poll interval default 8 hours (`kDefaultPollInterval`) [V `components/sync/engine/polling_constants.h`]; the server can change it with `ClientCommand`.

### 5.2 Options

| Option | Data types | Conflicts | E2EE | Effort | Rebase risk | Verdict |
|---|---|---|---|---|---|---|
| **A. Chromium engine + own server** (recommended) | All Chromium types; new Orbverse types by adding a `DataType` | Proven (per-type bridges, server versions, tombstones) | Nigori custom passphrase (exists) | Client M (auth, URL, invalidations, key provisioning, UI), server L | Medium–high: auth/sign-in code churns (Chrome moving to transport mode) | **Chosen** |
| B. Custom lightweight engine (own JSON/CRDT protocol, bridges to BookmarkModel, PasswordStore, …) | Each type hand-written | Own design per type | Own (XChaCha20 per record) | XL (6–12 months for parity) | Medium (model APIs also churn) | Rejected: re-implements years of work, worse conflict handling |
| C. Encrypted file sync into OneDrive/Drive folder (PLAN "later" idea) | Bookmarks/workspaces export only | Last-writer-wins file | Easy | M | Low | Rejected as the main path; can stay as offline backup |
| D. Firefox Sync protocol (syncstorage-rs) | Would need all bridges anyway | Client-side | onepw | XL | — | Rejected |

### 5.3 What we change in the engine (minimal set)

1. `SyncAuthManager`: make `DetermineAccountToUse` and `RequestAccessTokenNow` virtual; add `OrbSyncAuthManager` that returns a synthetic `CoreAccountInfo` (`account_id = "orb:" + account_id`, `gaia = GaiaId("orb:" + account_id)`, email = display e-mail or `"Orbverse account"`), `is_sync_consented = true` (as Brave) [U: transport-mode interplay §14 R1], and gets access tokens from `OrbAccountService`.
2. `SyncServiceImpl` construction: create `OrbSyncAuthManager` instead of `SyncAuthManager` (factory hook).
3. Default server URL → `https://api.orbverse.in/v1/sync` in `GetSyncServiceURL` (keep `--sync-url` for tests).
4. HISTORY: encryption policy → `kEncryptedIfCustomPassphraseSet`; remove the encrypt-everything precondition stop in `HistoryDataTypeController`.
5. HISTORY_DELETE_DIRECTIVES: encryption policy → encrypted [U].
6. Disable never-encrypted Google types (PRIORITY_PREFERENCES, USER_EVENTS, USER_CONSENTS, SECURITY_EVENTS, SHARING_MESSAGE, password-sharing invitations, collaboration/shared tab groups, AI/Gemini/skill/notebook/journey/contextual task, cookies, wallet types) in `ChromeSyncClient` controller creation [U exact list per 159].
7. DeviceInfo minimisation (H1).
8. Invalidations: new `OrbInvalidationsClient` (WebSocket) calls `SyncService::TriggerRefresh`; server sets poll interval 30 min as fallback.
9. Keyed client-tag hashes (H2) and padding (H3) in hardening.

### 5.4 Initial Nigori without keystore keys

At account creation the first PC builds a complete **custom-passphrase Nigori** itself (reusing Chromium's `CryptographerImpl` / `NigoriKeyBag` code: new random Nigori key, keybag encrypted with the scrypt key from `P_nigori`, `passphrase_type = CUSTOM_PASSPHRASE`, `custom_passphrase_key_derivation_method = SCRYPT_8192_8_11` with a random salt, `encrypt_everything = true`, all `encrypt_*` flags true, `custom_passphrase_time`) and uploads it with `PUT /v1/account/nigori`. The `AccountStore` stores it as the server-defined permanent Nigori node. On first `GetUpdates` the bridge sees a "regular Nigori" and needs a passphrase; `OrbAccountService` answers `SetDecryptionPassphrase(P_nigori)` automatically (no UI). The server never generates or returns keystore keys (`encryption_keys` stays empty), so it can never decrypt anything. Fallback if constructing Nigori outside the bridge proves brittle [U]: let the server return a random keystore key, hold all data types behind `SyncSetupInProgressHandle` until `SetEncryptionPassphrase(P_nigori)` has been committed, and then have the server delete that keystore key; the guard in §4.10 rejects any data commit before a custom-passphrase Nigori exists.

---

## 6. Server design

### 6.1 Free-plan limits that shape the design [V Cloudflare docs, 2026-12-28]

| Product | Free limit | Note |
|---|---|---|
| Workers | 100,000 requests/day (reset 00:00 UTC = 05:30 IST); **10 ms CPU** per request; 128 MB; 50 external + 1,000 internal subrequests per request; 5 cron triggers | `workers/platform/limits` |
| Durable Objects (SQLite only on free) | 100,000 requests/day; 13,000 GB-s duration/day; rows read 5 M/day; **rows written 100,000/day**; 5 GB stored total; **1 GB per object**; ~1,000 req/s per object | `durable-objects/platform/pricing`, `limits`, FAQ. If the daily row limits are exceeded, objects cannot start until reset |
| D1 | rows read 5 M/day; **rows written 100,000/day**; 5 GB total; 10 databases; 500 MB per database on free [U current value]; queries fail when daily limits are exceeded (enforced since 2026-09-01) | `d1/platform/pricing`, changelog |
| KV | 100,000 reads/day; **1,000 writes/day**; 1 GB | Too few writes for sync; use only for rarely changing config |
| Email Sending | Free plan sends **only to verified destination addresses** | Not usable for customer codes at ₹0 → Brevo (300/day free) [U] or Resend (3,000/month, 100/day) [U] |
| Queues | 10,000 operations/day (free since 2026-02) | Optional for deletion jobs |
| Turnstile | free [U limits] | E-mail code requests |
| WebSockets | hibernating DOs bill no duration while idle; WebSocket messages count as DO requests (paid table lists them) [V pricing; ratio for incoming messages U] | push channel |

Whether D1 and Durable Object SQLite share one 100,000 rows-written pool is **[U]**; capacity math assumes they are shared (conservative).

### 6.2 Components

- **Worker `orb-api`** (TypeScript, Hono router, `@bufbuild/protobuf` with code generated from Chromium's `components/sync/protocol/*.proto` [V present], `@simplewebauthn/server` or a small own verifier, `jose`/WebCrypto Ed25519). Stateless: verifies JWTs, validates input sizes, routes.
- **Durable Object `AccountStore`** (SQLite, `new_sqlite_classes`), one per account (`idFromName(account_id)`): sync entities, Nigori, store birthday, version counter, envelopes, approvals, device revocation set, per-account rate counters, WebSocket hub.
- **D1 `orb-directory`**: accounts, identities, passkey credentials, devices, refresh-token families, e-mail code challenges, deletion queue. (Global lookups need an index across accounts, which DOs do not give.)
- **Secrets** (`wrangler secret`): JWT signing key (Ed25519, two keys for rollover, `kid`), OAuth client secrets, e-mail API key, server AEAD key for stored e-mail addresses, HMAC key for log pseudonyms.
- **Environments**: `api.orbtest.orbverse.in` (staging; the host is already in this session's network allowlist, so the owner may have that zone [U]) and `api.orbverse.in` (production). Custom domains need the zone on Cloudflare (free plan zone is fine) [§16 Q1].

### 6.3 D1 schema (`orb-directory`)

```sql
CREATE TABLE accounts (
  id TEXT PRIMARY KEY,               -- 16 random bytes, base64url
  created_at INTEGER NOT NULL,
  state TEXT NOT NULL DEFAULT 'active', -- active | deleting
  plan TEXT NOT NULL DEFAULT 'free',
  email_ct BLOB, email_hash BLOB UNIQUE, -- optional
  display_name_ct BLOB               -- AEAD under K_meta (client-side), opaque here
);
CREATE TABLE identities (            -- OIDC
  provider TEXT NOT NULL, subject TEXT NOT NULL, account_id TEXT NOT NULL,
  created_at INTEGER NOT NULL, PRIMARY KEY (provider, subject)
) WITHOUT ROWID;
CREATE TABLE passkeys (
  credential_id BLOB PRIMARY KEY, account_id TEXT NOT NULL, user_handle BLOB NOT NULL,
  public_key BLOB NOT NULL, sign_count INTEGER NOT NULL, transports TEXT,
  backup_eligible INTEGER, backup_state INTEGER, prf_capable INTEGER,
  aaguid BLOB, label_ct BLOB, created_at INTEGER, last_used_at INTEGER
) WITHOUT ROWID;
CREATE INDEX passkeys_account ON passkeys(account_id);
CREATE TABLE devices (
  id TEXT PRIMARY KEY, account_id TEXT NOT NULL, created_at INTEGER, last_seen_day INTEGER,
  device_pub_jwk TEXT NOT NULL,       -- DPoP key (public)
  hpke_pub BLOB, cert BLOB,           -- device certificate under K_sig (verified by clients only)
  name_ct BLOB, revoked_at INTEGER
);
CREATE INDEX devices_account ON devices(account_id);
CREATE TABLE token_families (
  id TEXT PRIMARY KEY, account_id TEXT NOT NULL, device_id TEXT NOT NULL,
  current_hash BLOB NOT NULL, previous_hash BLOB, rotated_at INTEGER, revoked_at INTEGER,
  expires_at INTEGER NOT NULL
);
CREATE TABLE email_codes (
  email_hash BLOB PRIMARY KEY, code_mac BLOB NOT NULL, expires_at INTEGER, attempts INTEGER,
  code_challenge TEXT NOT NULL
) WITHOUT ROWID;
```

Write economy: `last_seen_day` is updated at most once per device per day; refresh rotation writes one row (update) per 10–60 minutes of active use (§10).

### 6.4 Durable Object schema (`AccountStore`, per account)

```sql
CREATE TABLE meta (k TEXT PRIMARY KEY, v BLOB) WITHOUT ROWID;
  -- birthday, next_version, nigori_entity_id, quota counters, created_at
CREATE TABLE entities (
  id TEXT PRIMARY KEY,               -- client_tag_hash for client-tagged types, else server id
  type INTEGER NOT NULL,             -- EntitySpecifics field number
  version INTEGER NOT NULL,          -- account-wide monotonic counter
  ctime INTEGER, mtime INTEGER,
  deleted INTEGER NOT NULL DEFAULT 0,
  parent_id TEXT, unique_position BLOB, folder INTEGER,
  server_tag TEXT,                   -- server-defined unique tag (bookmark roots, nigori)
  originator_cache_guid TEXT, originator_item_id TEXT,
  specifics BLOB NOT NULL            -- serialized EntitySpecifics (encrypted payload)
) WITHOUT ROWID;
CREATE INDEX entities_type_version ON entities(type, version);
CREATE TABLE envelopes (id TEXT PRIMARY KEY, kind TEXT, ark_v INTEGER, device_id TEXT,
                        cred_id BLOB, body BLOB NOT NULL, created_at INTEGER) WITHOUT ROWID;
CREATE TABLE approvals (id TEXT PRIMARY KEY, new_device_id TEXT, hpke_pub BLOB,
                        nonce_commit BLOB, nonce BLOB, sealed BLOB, cert BLOB,
                        state TEXT, expires_at INTEGER) WITHOUT ROWID;
CREATE TABLE revoked (device_id TEXT PRIMARY KEY) WITHOUT ROWID;
```

Rows written per entity commit ≈ 2 (table + one index). Tombstones (`deleted=1`, `specifics` emptied except type) are kept 90 days, then purged by an alarm; a device silent longer than 90 days receives `NOT_MY_BIRTHDAY`-style reset (birthday kept, client told to re-download via `MIGRATION_DONE` [U best code]).

### 6.5 Sync protocol handling (subset of Chromium's protocol, behaviour modelled on go-sync)

| Message | Server behaviour |
|---|---|
| `GetUpdates` | For each requested type: read rows with `version > progress_marker.token` ordered by version, up to 500 entities per response (go-sync uses 500 [V]); return `changes_remaining`; new progress tokens; `store_birthday`; `encryption_keys` always empty; first request of a type creates server-defined permanent nodes (bookmarks: `bookmark_bar`, `other_bookmarks`, `synced_bookmarks`; Nigori comes from §5.4). |
| `Commit` | Check birthday; per entry: new (version 0) → insert with `id` = client tag hash or new server id (return the mapping); update → optimistic concurrency (`entry.version == row.version` else `CONFLICT`); delete → tombstone. Max batch size 90 entries (as go-sync [V]) advertised via `ClientCommand.max_commit_batch_size`; per-entity limit 256 KB; per-request 2 MB. Server-side guards §4.10. Notify other devices over WebSocket after the transaction. |
| `ClearServerData` / reset | New birthday, delete all entities and envelopes except recovery/PRF if the call is a key-preserving reset [owner UX choice §8.8]. |
| Errors | `NOT_MY_BIRTHDAY`, `THROTTLED` (with `retry_delay` when the account or the whole service hits its daily budget), `TRANSIENT_ERROR`, `CONFLICT`, `DISABLED_BY_ADMIN` for revoked devices. |
| `ClientCommand` | `set_sync_poll_interval = 1800` s (with push) / 900 s (without push), `max_commit_batch_size = 90`, `sessions_commit_delay_seconds = 30` [U field name], `gu_retry_delay_seconds`. |

Quotas per account (free): 50,000 entities total, HISTORY 10,000 entities / 90 days (oldest purged by alarm), 50 MB stored, 10 devices (go-sync uses 50 [V]; we use 10). Over quota → `Commit` response `OVER_QUOTA` for that type [U Chromium handling] and a status in the account page.

CPU budget: protobuf decode/encode of a 90-entry commit is ~1–3 ms in V8 [U, measure]; the Worker itself only verifies the JWT (Ed25519 verify < 1 ms) and streams the body to the DO. DO CPU limits on the free plan [U].

### 6.6 HTTP API (v1)

All JSON except `/v1/sync/command`. `Content-Type` checked, bodies ≤ 64 KB (sync ≤ 2 MB). Versioning: path prefix `/v1`; additive fields only; breaking changes → `/v2` with both served for 12 months; clients send `Orb-Client: orbverse/<version> (win)`; server can answer `426 Upgrade Required` with a message for retired clients.

| Method & path | Auth | Purpose |
|---|---|---|
| `POST /v1/auth/passkey/register/options` | none or bearer (adding a passkey) | Returns creation options + stateless challenge token (HMAC, 5 min) |
| `POST /v1/auth/passkey/register/verify` | same | Creates account (if new) + passkey; returns sign-in ticket |
| `POST /v1/auth/passkey/login/options` | none | Discoverable-credential request options + challenge token |
| `POST /v1/auth/passkey/login/verify` | none | Verifies assertion; returns sign-in ticket |
| `GET /v1/auth/oidc/{google\|microsoft}/start?code_challenge=&state=` | none | Redirects to provider (server keeps provider PKCE + nonce in a signed cookie) |
| `GET /v1/auth/oidc/callback` | none | Verifies ID token; finds/creates account; `302 https://accounts.orbverse.in/native/done#ticket=…&state=…` |
| `POST /v1/auth/email/start` | Turnstile token | Sends a 6-digit code (rate-limited) |
| `POST /v1/auth/email/verify` | none | Verifies code; returns sign-in ticket |
| `POST /v1/auth/token` | DPoP | Ticket or refresh → tokens |
| `POST /v1/auth/logout` | bearer | Revokes this device's family |
| `GET /v1/account` | bearer | Account summary: methods, devices, envelope kinds present, plan, usage |
| `DELETE /v1/account/passkeys/{id}`, `DELETE /v1/account/identities/{provider}` | bearer + recent auth | Remove a method (not the last one) |
| `GET /v1/account/envelopes` | bearer | Envelopes for this account (rate-limited 10/h) |
| `PUT /v1/account/envelopes/{id}`, `DELETE …/{id}` | bearer + recent auth | Store/remove envelopes |
| `PUT /v1/account/nigori` | bearer | Initial custom-passphrase Nigori (only when none exists or after reset) |
| `POST /v1/account/devices/approvals` | bearer (unlocked=false) | New device asks for approval |
| `POST /v1/account/devices/approvals/{id}/commit`, `/reveal`, `/complete`, `/deny` | bearer | SAS commit-reveal, sealed ARK upload |
| `DELETE /v1/account/devices/{id}` | bearer + recent auth | Revoke device |
| `POST /v1/sync/command/` | bearer | Chromium sync protocol |
| `GET /v1/sync/events` | bearer (WebSocket upgrade) | Push channel |
| `POST /v1/sync/reset` | bearer + recent auth | Start over / re-key |
| `GET /v1/account/export` | bearer + recent auth | Server-held data as JSON (metadata + encrypted blobs); the client offers a decrypted export locally |
| `DELETE /v1/account` | bearer + recent auth | Immediate deletion (§11.2) |

Destructive actions (`/sync/reset`, `DELETE /v1/account`, removing the last passkey) also notify all other devices (push + e-mail if present).

### 6.7 Abuse protection and rate limits

- Unauthenticated endpoints: Turnstile on e-mail code requests (the e-mail form runs on `accounts.orbverse.in`, where Turnstile works; a `chrome://` page cannot host it [U]); per-IP and per-e-mail limits (5 codes/hour/e-mail, 20/hour/IP-/64) kept in a small sharded `RateLimiter` DO (counters in memory with a 1-minute alarm flush, so they cost requests but few row writes); Workers Rate Limiting binding if available on free [U].
- Passkey endpoints are cheap and need no Turnstile (stateless HMAC challenges, no writes until verify succeeds).
- Account creation: 3 new accounts/IP/day; device limit 10; quotas above.
- Global brake: a "budget" counter in a singleton DO; when 85 % of the daily Worker/DO budget is used, non-interactive sync is throttled (`THROTTLED` with retry after 00:00 UTC) so sign-in and interactive actions still work. The account page then shows "Sync is paused until 05:30 IST" (reset time localised).
- Cloudflare WAF free managed rules + one rate-limiting rule on `/v1/auth/*` [U free-plan rule count].

### 6.8 E-mail at ₹0

Use **Brevo** transactional API free tier (300 e-mails/day, Brevo branding) [U] as primary and **Resend** free (100/day) [U] as fallback, both over HTTPS from the Worker (one external subrequest). DNS: SPF, DKIM, DMARC on `orbverse.in`. Templates: plain text + minimal HTML, monochrome, subject "Your Orbverse code: 482 913". The e-mail contains the code and, optionally, a link `https://accounts.orbverse.in/e/<token>` that only shows the same code (desktop users' default browser may not be Orbverse, so the code is the primary path). When the account moves to Workers Paid, Cloudflare Email Sending (3,000/month included, then US$0.35/1,000) [V] replaces both.

### 6.9 Observability without PII

- Workers Logs with sampling; log lines carry `acct = HMAC(daily_key, account_id)[0..8]`, route, status, latency, rows written, never IP, e-mail, user agent or tokens.
- Counters (Workers Analytics Engine if free [U], else daily aggregates in the budget DO): requests by route, sign-ins by method, sync commits by type, quota hits, errors.
- Alerts: daily usage > 70 % of any free limit (Cloudflare usage notifications [U]); error rate > 2 %.

### 6.10 Backups, retention, migration

- D1 Time Travel point-in-time restore (window on free plan [U]); DO SQLite point-in-time recovery (30 days [U for free]). Envelopes are double-written to D1 (small table) so a DO loss cannot strand recovery.
- Server data loss is survivable: clients hold full copies and re-upload after a birthday reset; only users who had lost all devices would lose data.
- Retention: tombstones 90 days; HISTORY 90 days; inactive accounts (no device seen for 24 months) get two e-mails/one in-app notice and are then deleted.
- Migration paths: (1) **Workers Paid** (same code); (2) self-host on `workerd` (Apache-2.0) with SQLite files; (3) port the DO logic to Node/Postgres (one table per §6.4, partitioned by account). Export tool: admin-only script reading each DO via a signed internal route.

---

## 7. Client integration (Chromium)

### 7.1 New files (`src-overlay/`, BSD header, one concern each)

| Path (under `src-overlay/`) | Contents |
|---|---|
| `chrome/browser/orbverse/account/orb_account_service.{h,cc}` | `KeyedService` per profile: state machine (signed out → signing in → signed in locked → unlocked), token refresh, device key, ARK storage, envelopes, approvals, Nigori provisioning, `SetDecryptionPassphrase`, sign-out |
| `…/account/orb_account_service_factory.{h,cc}` | `ProfileKeyedServiceFactory`; not for Incognito/Guest; depends on `SyncServiceFactory` |
| `…/account/orb_account_crypto.{h,cc}` | HKDF labels, envelope seal/open, recovery code encode/decode/checksum, SAS, HPKE wrap |
| `…/account/orb_account_store.{h,cc}` | `<profile>/Orbverse/account.bin` read/write via `ImportantFileWriter` + OSCrypt Async |
| `…/account/orb_api_client.{h,cc}` | `network::SimpleURLLoader` calls, DPoP proofs, JSON, retries with backoff, `credentials_mode = kOmit`, traffic annotations |
| `…/account/orb_device_key.{h,cc}` | `crypto::GetUnexportableKeyProvider` (TPM) with software fallback |
| `…/account/orb_signin_tab_helper.{h,cc}` + `orb_signin_navigation_throttle.{h,cc}` | Opens the sign-in tab, intercepts `https://accounts.orbverse.in/native/done` (only in that tab, only with matching `state`), cancels the navigation, hands the ticket to the service, closes the tab |
| `…/account/orb_invalidations_client.{h,cc}` | WebSocket client in the browser process (`network::mojom::NetworkContext::CreateWebSocket` [U API shape]), backoff, `TriggerRefresh` |
| `…/account/orb_prefs.{h,cc}` | Profile prefs `orbverse.account.*` (non-secret UI state only) |
| `components/sync/service/orb_sync_auth_manager.{h,cc}` | `SyncAuthManager` subclass (§5.3) — written from scratch (not copied from Brave, §12) |
| `chrome/browser/ui/webui/orbverse/account/account_ui.{h,cc}`, `account_page_handler.{h,cc}`, `account.mojom` | WebUI controller + Mojo (pattern of `orbverse/profiles`) |
| `chrome/browser/resources/orbverse/account/*` | Lit page: sign-in, unlock, recovery code, devices, sync types, security, data & privacy |
| `chrome/browser/ui/views/orbverse/account/device_approval_bubble_view.{h,cc}` | Prompt card under the menu button |
| `chrome/browser/orbverse/account/*_unittest.cc` | Unit tests (§13) |

### 7.2 Patches against existing files (lane `patches/orbverse/account/`)

| # | Patch | Files [V unless marked] | Effort | Risk |
|---|---|---|---|---|
| AC01 | `0001-build-wiring.patch` | `chrome/browser/BUILD.gn`, `chrome/browser/ui/BUILD.gn`, `components/sync/service/BUILD.gn` [U target name], `chrome/browser/resources/BUILD.gn` [U] | S | M |
| AC02 | `0002-sync-auth-manager-virtual.patch`: make `DetermineAccountToUse` a virtual member and `RequestAccessTokenNow` virtual; protected access to `access_token_info_`, `delegate_` | `components/sync/service/sync_auth_manager.{h,cc}` | S | M (churn) |
| AC03 | `0003-sync-service-auth-factory.patch`: inject `OrbSyncAuthManager` | `components/sync/service/sync_service_impl.{h,cc}` (constructor creates `SyncAuthManager` [V line ~229]), `chrome/browser/sync/sync_service_factory.cc` | M | H (churn) |
| AC04 | `0004-sync-url-default.patch` | `components/sync/base/sync_util.cc` | S | L |
| AC05 | `0005-history-encryptable.patch` | `components/sync/base/data_type.cc` (HISTORY, HISTORY_DELETE_DIRECTIVES policy), `components/history/core/browser/sync/history_data_type_controller.cc` | S | M (server-side assumptions in history bridge [U]) |
| AC06 | `0006-disable-plaintext-types.patch` | `chrome/browser/sync/chrome_sync_client.cc` [V file], controller builder [U] | M | M |
| AC07 | `0007-device-info-minimal.patch` (H1) | `components/sync_device_info/local_device_info_provider_impl.cc` [V], device-name source [U] | S | L |
| AC08 | `0008-webauthn-rp-for-account-webui.patch`: allow `chrome://account` to assert RP ID `orbverse.in` only | `chrome/browser/webauthn/chrome_web_authentication_delegate.cc` (`OverrideCallerOriginAndRelyingPartyIdValidation` is checked before the scheme check [V `content/browser/webauth/webauth_request_security_checker_impl.cc` ~l.186]); Blink exposure of `navigator.credentials` on WebUI [U] | S | M |
| AC09 | `0009-account-webui-registration.patch` | `chrome/browser/ui/webui/chrome_web_ui_configs.cc` [U], `chrome/common/webui_url_constants.{h,cc}` | S | L |
| AC10 | `0010-profile-menu-and-app-menu.patch`: account row, sync status, send-tab submenu | `chrome/browser/ui/toolbar/app_menu_model.cc` (after W06/P02/ui patches), `chrome/app/chrome_command_ids.h` (55500–55599) | M | M |
| AC11 | `0011-avatar-sync-error-badge.patch` | `chrome/browser/ui/views/profiles/avatar_toolbar_button*.cc` [U] | S | M |
| AC12 | `0012-send-tab-to-self-entry-points.patch` (tab context menu, address-bar share) | `send_tab_to_self` UI files [U] | M | M |
| AC13 | `0013-history-other-devices.patch`: restore "Tabs from other devices" in our redesigned history page (removed by `remove-uneeded-ui.patch` [V]) | `chrome/browser/resources/history/*` after WebUI 0007 | M | M |
| AC14 | `0014-profiles-copy.patch`: profiles page footnote "Profiles stay on this device unless you turn on sync for one." and account line per profile | Orbverse profiles WebUI (new files) + picker strings | S | L |
| AC15 | `0015-orbverse-syncable-prefs.patch`: register Orbverse prefs as syncable in the syncable-prefs allowlist (IDs in a reserved Orbverse block), mergeable dictionaries for `orbverse.adblock.sites` and the Protections sites dict | `chrome/browser/sync/prefs/chrome_syncable_prefs_database.cc` [V file], `src-overlay/.../adblock_prefs.cc`, `.../protections/orbverse_protections.cc` (flags `SYNCABLE_PREF`) | S | M |
| AC16 | `0016-sync-internals-branding.patch` (optional, keeps `chrome://sync-internals` [V] for support) | strings | S | L |
| AC17 | `0017-keyed-client-tag-hash.patch` (H2) | commit contribution + `ClientTagBasedDataTypeProcessor` [U paths] | L | H |
| AC18 | `0018-specifics-padding.patch` (H3) | `components/sync/nigori/cryptographer_impl.cc` encrypt path [V file] | M | M |
| AC19 | `0019-orb-workspaces-datatype.patch` (S3): new `DataType` + `EntitySpecifics` field ≥ 900001, bridge in `src-overlay/.../workspaces/workspace_sync_bridge.*` | `components/sync/base/data_type.{h,cc}`, `components/sync/protocol/entity_specifics.proto` [V file], `user_selectable_type.*`, histograms enums [U] | L | H |
| AC20 | `0020-sync-setup-ui-strings.patch` (errors/status strings; `orbverse_strings.grdp`) | grd | S | L |
| AC21 | `0021-clear-data-sync-awareness.patch`: "Delete browsing data" explains synced deletion | settings clear-data dialog (already restyled) [U] | S | L |
| AC22 | `0022-feature-flag.patch`: `orbverse::features::kAccounts` (default off until beta), switch `--orbverse-api=<url>` for tests | `chrome/browser/orbverse/…` + `about_flags.cc` [U] | S | L |

### 7.3 Account state machine (per profile, `OrbAccountService`)

```
kSignedOut ──sign-in ok──▶ kSignedInLocked ──ARK opened (PRF / approval / recovery / new account)──▶ kUnlocked
     ▲                         │  ▲                                                            │
     │                         │  └──────────── birthday changed, envelope for new ark_v ──────┤
     └──── sign out / family revoked / account deleted ◀───────────────────────────────────────┘
```

In `kUnlocked` the service sets the sync passphrase and enables the user's chosen types (`SyncUserSettings::SetSelectedTypes`), then calls `SyncService::SetSyncFeatureRequested()` [U name in 159]. In `kSignedInLocked`, sync stays off and the account page shows the unlock choices.

### 7.4 Browser-side sign-in flows (security-relevant details)

- **Passkey** (in `orbverse://account`, trusted code): the page calls `POST …/options` through Mojo (C++ fetches, so cookies and server JS are never involved), then `navigator.credentials.create/get` with RP ID `orbverse.in` (allowed by AC08 only for the `chrome://account` origin), PRF salt from the server, and returns the result plus the PRF output to C++ via Mojo. `clientDataJSON.origin` is `chrome://account`; the server accepts exactly `chrome://account` and `https://accounts.orbverse.in` (future web dashboard).
- **Google / Microsoft / e-mail**: C++ creates `state` (128-bit) and PKCE `code_verifier` (256-bit, S256), opens a **separate small window or a new tab** to `https://accounts.orbverse.in/signin?method=google&state=…&code_challenge=…`. The page (static assets, no keys) redirects to the provider; the server's callback redirects to `https://accounts.orbverse.in/native/done#ticket=…&state=…`. `OrbSigninNavigationThrottle` (attached only to that WebContents) matches host, path and `state`, cancels the navigation, and `OrbAccountService` exchanges `ticket + code_verifier + device key` at `/v1/auth/token`. A loopback redirect (RFC 8252) is not needed because the browser itself is the client; this avoids firewall prompts and port issues in MSIX. Google's embedded-browser block targets webviews, not full browsers [U: verify with ungoogled UA; ungoogled users report Google sign-in on websites works].
- **Why not run everything on the website**: a web page from our server could be modified to exfiltrate PRF outputs or recovery codes. Keeping key material in the WebUI + C++ makes the server unable to steal keys even if compromised (§2.2).

### 7.5 Token and key storage on Windows (MSIX)

- `account.bin` (per profile): `{account_id, device_id, refresh_token, device_key_wrapped, hpke_sk, ark (ark_v), cached P_nigori bootstrap token handled by Chromium}`, serialized as a small protobuf, encrypted with OSCrypt Async (DPAPI-wrapped AES-256-GCM key) [V SECURITY-SPEED-PLAN §13.1]. MSIX virtualises `%LOCALAPPDATA%` per package; DPAPI works per Windows user inside MSIX [U: confirm in M-A1 smoke test].
- TPM key: `UnexportableKeyProvider` on Windows uses the CNG Platform Crypto Provider (TPM 2.0 → ECDSA P-256) [V header comment]; works for per-user processes [U in AppContainer-less MSIX full-trust]. Fallback: software key (DPAPI) and a lower-trust flag reported to the server (for future risk decisions only).
- Portable zip: works, but `account.bin` only opens for the same Windows user (DPAPI); document like passwords today.

### 7.6 Interplay with ungoogled patches

| ungoogled change | Effect | Our handling |
|---|---|---|
| `disable-gaia.patch` | Gaia fetches dead | Not used; `OrbSyncAuthManager` bypasses Gaia/IdentityManager tokens |
| `disable-gcm.patch` | No FCM invalidations | `OrbInvalidationsClient` WebSocket + poll fallback |
| `remove-unused-preferences-fields.patch` | Sign-in sections removed from menus/picker | We add our own account row (AC10); do not restore Google sign-in |
| `remove-uneeded-ui.patch` | History "Tabs from other devices" removed | AC13 adds our version |
| Domain substitution | Google sync URLs rewritten | AC04 sets our URL; our domains are not on the substitution list [V `domain_substitution.list` targets Google domains] |
| `toggle-translation-via-switch`, `disable-ai` | unrelated | — |
| Empty API keys (`flags.gn`) | Google services off | Sync factory has no key gate [V] |

No upstream patch needs to be skipped (`patches/skip-upstream.txt` unchanged) [U until AC03 is written].

### 7.7 Local profiles and workspaces

- Binding: `OrbAccountService` is per profile; the account id is stored in `ProfileAttributesStorage` extra data [U API] so the picker and `orbverse://profiles` can show "Synced as …". Binding the same account to a second profile on the same PC is refused with "This account is already used by Work. Switch to that profile?" (avoids duplicate cache GUIDs and confusing merges).
- Signing in merges: Chromium's initial sync merges local bookmarks/passwords with the server (bridges' `MergeFullSyncData`) [V behaviour in Chromium]. The flow offers "Keep this profile's data and merge" (default) or "Use only the synced data" (local types are cleared first).
- Sign-out per profile: "Sign out and keep data" (default) or "Sign out and remove synced data from this PC".
- Workspaces: synced as `ORB_WORKSPACE` entities (one per workspace, client tag = workspace UUID) in S3; until then they stay local, and the existing export/import keeps working. Window↔workspace binding stays local (session file).

### 7.8 Command ids (proposed range 55500–55599)

```cpp
#define IDC_ORB_ACCOUNT_MENU            55500  // submenu placeholder
#define IDC_ORB_ACCOUNT_SIGN_IN         55501
#define IDC_ORB_ACCOUNT_MANAGE          55502  // orbverse://account
#define IDC_ORB_SYNC_SETTINGS           55503  // orbverse://account/sync
#define IDC_ORB_SYNC_NOW                55504
#define IDC_ORB_SYNC_FIX_ERROR          55505
#define IDC_ORB_ACCOUNT_UNLOCK          55506
#define IDC_ORB_ACCOUNT_SIGN_OUT        55507
#define IDC_ORB_DEVICE_APPROVAL_SHOW    55508
#define IDC_ORB_SEND_TAB_MENU           55509  // submenu placeholder
#define IDC_ORB_SEND_TAB_DEVICE_FIRST   55510  // 55510-55529: device rows
#define IDC_ORB_SEND_TAB_DEVICE_LAST    55529
#define IDC_ORB_TABS_FROM_DEVICES       55530  // opens history "Other devices"
#define IDC_ORB_ACCOUNT_RANGE_LAST      55599
```

### 7.9 Privacy defaults in the client

- `kAccounts` feature off until beta; no network request to `api.orbverse.in` until the user opens the sign-in flow (no "is this user signed in?" pings for signed-out profiles).
- Consent screen before the first sync lists what syncs and states "Encrypted on this PC. Orbverse can't read it."
- Incognito/Guest: never signed in; send-tab to Incognito not offered.

---

## 8. UX flows and screens

### 8.1 Design rules (DESIGN.md applied)

- Pages 704 wide (960 with the 170-wide section list), rows 44, 28 between sets; fields fully round on `fill`; prompt cards 320–360 wide, radius 18, padding 18, gap 14; main button `ink` on `base` text, others `sel`; no lines between rows; Lucide 16 px icons stroke 1.5; Geist 13/20; recovery code and comparison codes in Geist Mono; British spelling, short plain sentences.
- Motion: none beyond existing rules; the "Syncing…" indicator is a 2 px `ink` line under the status row using the loading-bar animation (0.9 s), off under `prefers-reduced-motion`; state changes cross-fade 120 ms only when motion is allowed.
- Colour: errors that need action use `caution`; nothing uses an accent colour.
- **New design boards needed** (designer or Claude-drawn mock-ups for owner approval): `AccountSignIn`, `AccountUnlock`, `RecoveryCode`, `SyncChoose`, `AccountPage`, `Devices`, `DeviceApprove` (card), `AccountMenuRow`, `SyncError` (§16 Q9).

### 8.2 Entry points

1. App menu, top: a two-line row (48 min height, radius 12): avatar initials (profile hue), line 1 profile name, line 2 `dim`: "Sign in to sync" / "Synced" / "Sync paused" (`caution` icon) / "Unlock to sync". Chevron opens the account submenu: "Sync now", "Send tab to your devices ›", "Tabs from other devices", "Manage account", "Sign out".
2. `orbverse://account`, also linked from Settings → "Account and sync" (replacing ungoogled's removed People section) and from `orbverse://profiles` rows.
3. First-run page (ungoogled's `first-run-page.patch` exists [V]): one optional row "Sync across your PCs → Sign in" — never a blocking step.

### 8.3 Flow A: new account with a passkey (≈ 4 clicks)

1. Account page, signed-out state: title "Sync across your devices" (24/32), body `dim`: "Bookmarks, passwords, tabs and settings, encrypted on this PC. Orbverse can't read them." Buttons (stacked pills, 36 high): **Continue with a passkey** (`ink`), Continue with Google, Continue with Microsoft, Continue with email (`sel`). Footnote: "Orbverse works fully without an account."
2. Passkey: Windows Hello sheet (system UI). Server creates the account.
3. PC generates ARK, uploads initial Nigori, PRF envelope (if supported) — shown as a short "Setting up encryption…" row.
4. **Recovery code** card: title "Save your recovery code", text "If you lose all your devices, this code is the only way to get your synced data back. Orbverse can't reset it." Code in Geist Mono in a `fill` box; buttons Copy, Save as file, Print; then field "Type the last 4 characters to confirm" → **Continue**. (Skippable only by an explicit "Skip — I accept I may lose my data" link when a PRF passkey exists [§16 Q5].)
5. **Choose what to sync** (switch rows, 44 high): Bookmarks, Passwords, Open tabs, Reading list, Settings, Themes, Extensions, Search engines, Saved tab groups (on); History (off at launch, sub: "Last 90 days"), Autofill entries (off); Workspaces, Ad blocker and Protections (when S3 ships). **Turn on sync** (`ink`).
6. Page shows status row "Synced just now" with `check`.

### 8.4 Flow B: second PC, PRF passkey (automatic unlock)

Continue with a passkey → choose phone (QR, hybrid) or a synced passkey provider → Windows Hello/phone prompt → PRF output opens the envelope → "Choose what to sync" (pre-filled from the account's synced choices) → Turn on sync.

### 8.5 Flow C: second PC without PRF (Google/Microsoft/e-mail or non-PRF passkey)

1. Sign-in completes → **Unlock your synced data** page: rows "Approve from another device" (`laptop`), "Use your recovery code" (`key-round`), "Start over" (`rotate-ccw`, `dim`, sub: "Erases synced data on the server. Data on this PC stays.").
2. Approve: this PC shows "Open Orbverse on a device that's already signed in. Check this code matches: **482 913**". Other PC (if running) gets a prompt card under the menu button: title "Allow a new device?", second line "Orbverse on Windows · requested just now", the same code in Geist Mono, buttons Deny / **Allow** (Allow needs Windows Hello on that PC when available [U `IsBiometricAuthenticationBeforeFillingEnabled`-style reauth API]). If that PC is closed, it shows the card at next start (approvals live 10 minutes; the new PC can re-request).
3. Recovery code: field with automatic grouping, checksum error inline ("That code doesn't look right. Check the characters.").
4. Unlock succeeds → choose what to sync → done.

### 8.6 Flow D: e-mail code

Continue with email → sign-in window on `accounts.orbverse.in` styled like our pages: field "Email" → Turnstile (invisible/managed) → "We sent a code to n•••@example.com" → 6-box code field → window closes itself (intercepted redirect) → Flow C step 1 (an e-mail sign-in never unlocks data by itself).

### 8.7 Flow E: devices and lost device

Account page → Devices: two-line rows "Laptop — This device", "Desktop — Last synced today"; `x` opens card "Remove Desktop?" with switch "It was lost or stolen" (sub: "Also changes your encryption key. Takes a minute.") → Remove. Removed PC is signed out at its next request and shows "This device was removed from your account. Your data on this PC is still here." with Sign in again.

### 8.8 Flow F: sign out, start over, delete account

- Sign out: card "Sign out of Orbverse on this profile?" options (radio) "Keep data on this PC" (default) / "Remove synced data from this PC" → Sign out.
- Start over (reset): card with `caution` title "Erase synced data?" body "Your other devices will sign out of sync until you sign in again. Data on each PC stays." → type "erase" → Erase.
- Delete account: Data & privacy → "Delete account" → re-auth → card "Delete your Orbverse account? Synced data is erased from the server now. Data on your PCs stays." → Delete. E-mail confirmation if an address exists.

### 8.9 Status and errors (sync status row + menu line 2)

| State | Text | Action |
|---|---|---|
| Up to date | "Synced just now" / "Synced 5 min ago" | Sync now |
| Syncing | "Syncing…" (+ 2 px line) | — |
| Offline | "Offline. Changes will sync later." | — |
| Daily free limit hit | "Sync is paused until 05:30" (local time of 00:00 UTC) | — |
| Auth expired / family revoked | "Sign in again to keep syncing" (`caution`) | Sign in |
| Locked | "Unlock to sync" | Unlock |
| Device removed | "This device was removed from your account" | Sign in |
| Over quota | "History is full. Older history isn't synced." | Manage |
| Server too old/new client | "Update Orbverse to keep syncing" | Get update (Store) |

### 8.10 Accessibility

Keyboard-complete flows, `aria-live="polite"` status row, code fields as one input with `inputmode="numeric"` and `autocomplete="one-time-code"`, focus ring 2 px `dim`, contrast ≥ 4.5:1 on every tint, Windows Hello prompts announced by the OS.

---

## 9. Data types

| Orbverse feature | Chromium `DataType` | Encrypted with our patches | Default | Server-visible leakage before H2/H3 | Notes |
|---|---|---|---|---|---|
| Bookmarks | BOOKMARKS | yes (custom passphrase) [V policy] | on | tree shape, counts | GUID tags (safe) |
| Passwords (+ notes) | PASSWORDS | always [V] | on | **site+username guessable via tag hash** | H2 before GA (§16 Q6); breach check stays HIBP local |
| Passkeys | WEBAUTHN_CREDENTIAL | — | **no** | — | GPM passkeys need Google's enclave; Windows Hello/provider passkeys stay in Windows/1Password etc. |
| Addresses | AUTOFILL_PROFILE / CONTACT_INFO | AUTOFILL_PROFILE yes; CONTACT_INFO never [V] | off | — | Enable only if 159 still stores addresses in AUTOFILL_PROFILE [U] |
| Autocomplete entries | AUTOFILL | yes | off (Chrome disables it for new custom-passphrase users [V comment]) | **values guessable** | After H2 |
| Payment cards | wallet types | — | no | — | Google Pay only |
| History | HISTORY (+ HISTORY_DELETE_DIRECTIVES) | yes after AC05 | off at launch | counts, visit times (mtime) | 90-day window, 10,000 entities |
| Open tabs | SESSIONS | yes | on | write frequency | Throttled commits (server `sessions_commit_delay`) |
| Send tab | SEND_TAB_TO_SELF | yes | on (with Open tabs) | — | Push makes it near-instant |
| Saved tab groups | SAVED_TAB_GROUP | yes | on | — | Shared groups (collaboration) disabled |
| Workspaces | **ORB_WORKSPACE** (new, AC19) | yes | on (S3) | — | URLs/titles/groups/pins only, like export v1 (no page state) |
| Settings | PREFERENCES | yes | on | pref names guessable | Allowlist only (Chromium syncable-prefs database) |
| Ad blocker allowed sites, list choices | PREFERENCES (`orbverse.adblock.*`) | yes | on (S3) | — | Mergeable dict; custom rules via syncable pref if ≤ 100 KB, else ORB type [U storage of rules] |
| Protections exceptions | PREFERENCES (Protections sites dict) | yes | on (S3) | — | Mergeable dict |
| Reading list | READING_LIST | yes | on | **URLs guessable** | After H2 or accept (§16 Q6) |
| Extensions list | EXTENSIONS | yes | on | **extension ids guessable** | Install from the Web Store is blocked by ungoogled (`disable-webstore-urls`) → show "Install on this PC" prompts instead of silent install [U] |
| Extension settings (`chrome.storage.sync`) | EXTENSION_SETTINGS | yes | on | — | Valuable for password managers, uBO settings |
| Themes | THEMES | yes | on | — | |
| Search engines | SEARCH_ENGINES | yes | on | — | |
| Spellcheck words | DICTIONARY | yes | on | — | |
| Installed web apps | WEB_APPS | yes | off | — | |
| Device list | DEVICE_INFO | **never** [V] | always | generic name after H1 | Friendly names in `K_meta` blob |
| Google-only / plaintext | PRIORITY_PREFERENCES, USER_EVENTS, USER_CONSENTS, SECURITY_EVENTS, SHARING_MESSAGE, password sharing, collaboration, AI/Gemini/skill/notebook/journey/contextual task, cookies, printers, OS types | — | disabled | — | Server allowlist rejects them |

Conflict handling: Chromium's per-type rules apply (server-version optimistic concurrency, bridges resolve: bookmarks by position/GUID, passwords newest-wins per tag, prefs last-writer-wins with mergeable dictionaries/lists merged). Orbverse prefs that are dictionaries are registered as mergeable so two PCs adding allowed sites at once both survive.

---

## 10. Capacity and cost

### 10.1 Per-user model (assumptions, to be measured in beta)

| Item | Light user | Typical user | Heavy user |
|---|---|---|---|
| Devices active per day | 1 | 1.5 | 2.5 |
| Bookmarks / passwords | 200 / 50 | 1,000 / 200 | 5,000 / 800 |
| Stored (history off) | 0.3 MB | 1.5 MB | 6 MB |
| Stored (history on, 90 days) | +2 MB | +7 MB | +20 MB (capped by 10,000 entities ≈ 8 MB) |
| Entity writes/day (history off): sessions/tabs 60–150, prefs/bookmarks/passwords 5–20, device info 1 | 30 | 100 | 300 |
| Extra entity writes/day with history | +40 | +150 | +400 |
| Worker requests/day (start-up GetUpdates ×2–3, commits batched by nudge delays, polls every 30 min while open, WebSocket connects, token refresh ~10) | 20 | 45 | 100 |

Rows written ≈ 2 × entity writes + directory writes (token rotation ~10, last-seen 1) ≈ **typical 210/day (history off), ~510/day (history on)**.

### 10.2 Free-tier capacity (typical user)

| Limit | Free | Per typical DAU | DAU supported |
|---|---|---|---|
| Rows written (assumed shared D1 + DO) | 100,000/day | 210 (history off) / 510 (on) | **~475 / ~195** if shared; **~950 / ~390** if separate pools [U] |
| Worker requests | 100,000/day | 45 | ~2,200 |
| DO requests | 100,000/day | ~45 + pushes | ~2,000 |
| DO duration | 13,000 GB-s/day | hibernation ⇒ ~0.5 GB-s | ~26,000 |
| Storage (DO SQLite 5 GB + D1 5 GB) | 5 GB | 1.5 MB (off) / 8.5 MB (on) | ~3,300 / ~590 registered |
| E-mail codes (Brevo free) | 300/day | ~0.05 (passkey-first) | ~6,000 |

Rows written is the binding limit. **Write-reduction measures** (part of M-A2): (1) raise Chromium's sessions commit delay via `ClientCommand` (fewer tab entity writes); (2) skip the index write for unchanged `(type, version)` by storing version in the primary row only for types read rarely [U]; (3) batch D1 directory writes (token rotation every 60 min instead of 10 by using 60-minute access tokens on TPM-backed devices); (4) log-structured option: one row per commit batch with periodic compaction (cuts rows ~10× for sessions/history) — implement only if beta data shows the need. With (1)+(3), typical rows/day drop to ~120 (history off) → **~800 DAU shared-pool, ~1,600 separate**; the headline in §0 ("800–1,600 DAU") assumes these measures, and is **[U] until measured**.

### 10.3 Cost cliff table

| Stage | Users (typical, history off) | Monthly cost | Trigger |
|---|---|---|---|
| Free | up to ~800–1,600 DAU / ~3,000 accounts | ₹0 | rows written or storage at 80 % for 7 days |
| Workers Paid | up to ~50,000 DAU | US$5 base (~₹450) + usage: 10 M requests, 50 M rows written, 25 B rows read included; storage 5 GB + US$0.20/GB-month (DO) or US$0.75/GB-month (D1); e-mail 3,000 incl. [V Cloudflare pricing] | — |
| Example 10,000 DAU | | requests ~13.5 M/month (+US$1.05), rows written ~36 M (incl.), storage ~30 GB (+US$5), e-mail via Cloudflare (incl.) → **≈ US$11–15/month (~₹1,000–1,300)** | |
| Example 50,000 DAU | | requests ~68 M (+US$17), rows ~180 M (+US$130), storage ~150 GB (+US$29) → **≈ US$180/month** | consider log-structured storage (cuts rows 5–10×) |

Paid features (future "Orbverse Plus") can fund the paid plan; the account model already carries `plan`.

---

## 11. Privacy and legal

### 11.1 Consent and transparency

- Opt-in only; plain-language consent screen (what syncs, encrypted on the PC, what metadata the server sees, where servers are: Cloudflare's global network; D1 jurisdiction can be pinned (EU/US jurisdictions exist [V changelog]; no India jurisdiction [U])).
- Privacy policy and a "How Orbverse sync encryption works" page (this §4 in plain English) published before beta.
- No analytics in the browser; server counters are aggregate (§6.9).

### 11.2 India DPDP Act 2023 and GDPR

| Duty | How met |
|---|---|
| Notice and consent (DPDP s.5–6; GDPR art. 6/13) | Consent screen + policy; withdrawal = sign out/delete |
| Purpose limitation, data minimisation | Only sync + account security; no ads; e-mail optional |
| Right to access/portability | `GET /v1/account/export` (server data) + local decrypted export (bookmarks HTML, passwords CSV with warning, JSON for the rest) |
| Right to erasure | `DELETE /v1/account`: DO `deleteAll()`, D1 rows deleted in one batch, e-mail ciphertext removed; backups age out within the PITR window (state this) |
| Breach notification (DPDP Board + users; GDPR 72 h) | Runbook in `docs/` (to write); E2EE limits impact to metadata |
| Grievance officer / contact (DPDP) | Owner to name one (§16 Q10) |
| Children (DPDP s.9: verifiable parental consent under 18) | Terms: account holders must be 18+ or have parental consent; no age data collected [legal review] |
| Cross-border transfer | DPDP allows transfers except to notified countries [U current list]; Cloudflare DPA |
| Processor agreements | Cloudflare DPA, Brevo/Resend DPA, Google/Microsoft OAuth terms |

Lawyer review is required before sale (already an owner step in `docs/STATUS.md`).

### 11.3 Logging

No IP, e-mail, user agent, token, or ciphertext in logs; pseudonymous account tags rotate daily; retention of logs ≤ 7 days.

---

## 12. Licensing (closed-source product)

| Component | Licence | Use | Obligation |
|---|---|---|---|
| Chromium (sync engine, protos, BoringSSL) | BSD-3-Clause (+ BoringSSL ISC/OpenSSL) | Client and generated server protos | Attribution in credits (already handled for Chromium) |
| `brave/go-sync` | **MPL-2.0** [V LICENSE] | **Reference only** (behaviour, limits); no code copied | None if not copied. MPL is file-level copyleft; server-side use without distribution would not trigger source duty anyway, but clean-room TS avoids questions |
| `brave/brave-core` (`BraveSyncAuthManager`) | MPL-2.0 [V header] | Design reference only | Do **not** copy into the browser (distributing modified MPL files would require publishing those files) |
| Mozilla `syncstorage-rs` | MPL-2.0 | not used | — |
| Hono | MIT | server | notice |
| `@bufbuild/protobuf` | Apache-2.0 | server | notice |
| `@simplewebauthn/server` | MIT | server (optional) | notice |
| `jose` | MIT | server (optional) | notice |
| `workerd` (self-host path) | Apache-2.0 | optional | notice |
| Turnstile, Brevo, Resend, Google/Microsoft OIDC | service terms | server | accept ToS; Google OAuth app verification for `email` scope is not needed for basic scopes [U] |

No GPL/LGPL code is planned anywhere in the accounts stack.

---

## 13. Testing, observability, rollout

### 13.1 Unit tests (C++, `*_unittest.cc`, compiled in CI with the browser)

- `orb_account_crypto_unittest`: HKDF vectors, envelope round-trip, wrong AAD rejected, recovery code checksum and typo detection, SAS determinism, HPKE seal/open with RFC 9180 test vectors.
- `orb_account_service_unittest`: state machine, token rotation, reuse → sign-out, revoked → locked, passphrase provisioning with a mock `SyncService` (Chromium's `syncer::TestSyncService` [U name]).
- `orb_sync_auth_manager_unittest`: account info, credentials changed callbacks.
- Nigori provisioning test: build initial custom-passphrase Nigori, feed it to `NigoriSyncBridgeImpl` in its unit-test harness, expect "passphrase required" and successful decryption with `P_nigori`.

### 13.2 Server tests (no Windows needed; run on every PR, Ubuntu)

- `vitest` + `@cloudflare/vitest-pool-workers` (Miniflare/workerd) for Worker + DO + D1 [U package names current]; `wrangler dev --local` for manual runs.
- Protocol tests: golden `ClientToServerMessage` fixtures generated from Chromium's `LoopbackServer` behaviour; conflict, birthday, tombstone purge, quota, guards (§4.10), revoked device, throttling.
- WebAuthn tests with recorded attestation/assertion fixtures (including PRF extension outputs from a software authenticator).
- Load test script (k6 against staging) to measure rows written per simulated user.

### 13.3 End-to-end (Windows runner, after the relay build)

- Two Orbverse instances (two `--user-data-dir`s) with `--orbverse-api=http://127.0.0.1:8787` against `wrangler dev` started on the runner, plus a test-only switch that enables a **virtual authenticator** (Chromium's WebAuthn testing API via CDP `WebAuthn.addVirtualAuthenticator` with PRF support [U PRF in virtual authenticator]) and a test OAuth provider stub.
- Scenarios: create account on A → recovery code; sign in on B with recovery code → bookmark added on A appears on B (< 60 s with push); password conflict; send tab A→B; remove B from A → B locked; reset; delete account; offline edits then reconnect.
- Encryption check: dump the DO SQLite after the run and assert no plaintext URL/title from the test set appears (grep).

### 13.4 Rollout

| Phase | Audience | Gate |
|---|---|---|
| Internal | owner + testers, staging server | feature `kAccounts` via `chrome://flags` |
| Private beta | ≤ 200 invited users (invite codes) | crash-free, no plaintext leak in audits, rows/day per user measured |
| Public beta | everyone (opt-in), "Beta" label | capacity alarms set; H1 done; H2 done or affected types off |
| GA | default UI (still opt-in to sign in) | H2+H3, external security review of §4 (owner budget question), DPDP documents |

Kill switches: server `426`/maintenance responses; `ClientCommand` long poll intervals; feature flag in the next build.

### 13.5 Observability in the client

`chrome://sync-internals` stays available for support [V file exists]; `orbverse://account` has a hidden "Copy diagnostic info" (no data, only states, versions, error codes).

---

## 14. Risks

| # | Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|---|
| R1 | Upstream sync/sign-in churn (Chrome replacing Sync-the-feature with transport mode; `ConsentLevel::kSync` being deleted, comment in `sync_auth_manager.cc` [V]) breaks AC02/AC03 each release | High | High | Keep patches tiny; isolate logic in `src-overlay/`; follow Brave's rebases (same seams); add a CI compile-only target for `components/sync` + unit tests early |
| R2 | Metadata leaks via client-tag hashes before H2 | Certain until H2 | Medium | Ship affected types as beta/off; prioritise H2 |
| R3 | Free-tier write budget exhausted by sessions/history | Medium | Medium (sync paused until 05:30 IST) | Defaults (history off), commit delays, global brake, Paid plan at US$5 |
| R4 | Users lose all devices + recovery code | Medium | High for them | Mandatory recovery code confirmation; PRF passkeys; reminders every 6 months "Still have your recovery code?" |
| R5 | WebAuthn in a `chrome://` WebUI blocked in Blink [U] | Medium | Medium | Fallback: run the passkey ceremony in the sign-in tab on `accounts.orbverse.in` but compute the PRF-derived KEK only if the page is the bundled version verified by hash (weaker); or call the authenticator from C++ via `device::` FIDO APIs |
| R6 | Constructing initial Nigori outside the bridge fails validation | Medium | Medium | Fallback keystore-gated path (§5.4) |
| R7 | History bridge assumes server-side readable data [U] | Low–medium | Medium | Keep history off until tested |
| R8 | Durable Object / D1 free limits or pricing change | Medium | Medium | Monitoring; Paid plan ready; self-host path |
| R9 | Google blocks OAuth sign-in from Orbverse | Low | Low (passkey/e-mail remain) | Use Microsoft/e-mail; test early |
| R10 | Windows Hello PRF missing on Windows 10 and older Windows 11 builds [U] | Certain on Win10 | Low | Device approval + recovery code |
| R11 | Compile/test time: every client iteration needs a 1.5–3-day relay build | Certain | Medium | Server and WebUI tested independently; batch client changes; unit tests compile in the same build |
| R12 | E-mail deliverability on free tiers | Medium | Low | Passkey-first; two providers |
| R13 | Legal (DPDP rules, consumer law) | Medium | Medium | Lawyer review before public beta |

---

## 15. Milestones and patch breakdown

Effort in engineer-weeks (ew) for one engineer familiar with the repo. Client work waits on 1.5–3-day CI builds, so plan two client batches per milestone.

| Milestone | Scope | Patches / tasks | Effort | Risk | Exit criteria |
|---|---|---|---|---|---|
| **M-A0 Decision + design** | Owner approves this plan (D7 change), domain, providers; design boards §8.1 | docs, mock-ups | 1 ew | L | Approved boards; `PLAN.md` decision log updated |
| **M-A1 Server core** | Worker, D1 schema, `AccountStore` DO, sync protocol (GetUpdates/Commit/birthday/guards), JWT, passkey + recovery envelopes API, staging deploy, vitest suite | server repo (new, private) | 3–4 ew | M | Protocol fixtures pass; staging up on `api.orbtest.orbverse.in` |
| **M-A2 Client auth + sync on** | AC01–AC04, AC06, AC07, AC09, AC22; `OrbAccountService`, `OrbSyncAuthManager`, token store, device key, Nigori provisioning, `orbverse://account` (passkey sign-up/in, recovery code, choose types, status) | 10 patches + new files | 4–5 ew | H | Two PCs sync bookmarks/passwords/prefs through staging, encrypted (audit) |
| **M-A3 More sign-in + unlock** | Google/Microsoft OIDC, e-mail code (Brevo), sign-in tab + throttle, device approval (HPKE + SAS), devices page, revoke, sign-out options, AC08 PRF unlock | AC08, AC10, AC11 | 2–3 ew | M | Flows A–F pass E2E on Windows runner |
| **M-A4 Private beta** | Push (`OrbInvalidationsClient` + DO WebSocket), send tab entry points (AC12), history other devices (AC13), profiles copy (AC14), strings (AC20), clear-data (AC21), observability, rate limits, privacy docs | AC12–AC14, AC20, AC21 | 2 ew | M | Beta gate §13.4 |
| **M-A5 Hardening** | H1 done in A2; **H2 keyed tag hashes** (AC17), **H3 padding** (AC18), ARK rotation, history encryptable (AC05) + server window | AC05, AC17, AC18 | 3–4 ew | H | Leak audit: no guessable tags; history E2E |
| **M-A6 Orbverse data types** | Syncable Orbverse prefs (AC15: ad blocker, Protections), `ORB_WORKSPACE` type + bridge (AC19) | AC15, AC19 | 2–3 ew | H | Workspaces sync between PCs; merges keep both edits |
| **M-A7 GA** | External review of §4, DPDP documents, Store listing text, capacity review / Paid plan decision | — | 1–2 ew | M | GA gate |

Total: **~19–24 ew** to GA; **~10–14 ew** to private beta (M-A0…M-A4).

Order of patches in `patches/series`: after the workspaces/profiles block (AC10 touches `app_menu_model.cc` after W06, P02 and `ui/0005-app-menu.patch`; AC14 after profiles patches; AC13 after `webui/0007-history-layout.patch`).

---

## 16. Open questions for the owner (short)

1. **Domain**: is `orbverse.in` yours and on Cloudflare DNS? Use `api.orbverse.in` / `accounts.orbverse.in`, and `*.orbtest.orbverse.in` for staging?
2. **Approve changing D7** to "optional accounts, off by default"?
3. **Apple sign-in** needs a paid Apple Developer membership (~US$99/year). Skip for now?
4. **E-mail provider** for codes at ₹0: Brevo (300/day, shows Brevo branding) or Resend (100/day)? Or allow ~₹450/month for Cloudflare Workers Paid from day one (also lifts all limits)?
5. **Recovery code**: mandatory for everyone, or skippable when a PRF passkey exists?
6. **Before hardening H2**, sync passwords/reading list/extensions anyway (with a disclosed metadata caveat), or keep them off until H2?
7. **History sync** off by default at launch (capacity) — OK?
8. Keep Chromium's Nigori AES-128-CBC+HMAC (sound, reused) rather than re-engineering to AES-256-GCM?
9. Who draws the new account screens (designer, or Claude mock-ups in the existing design source for your approval)?
10. Name a grievance officer/contact for DPDP, and budget for a lawyer + optional external crypto review before GA?

---

## 17. Sources

Chromium 159.0.8154.112 (all [V], fetched 2026-12-28 from `https://raw.githubusercontent.com/chromium/chromium/159.0.8154.112/…`):
`components/sync/base/sync_util.cc`, `components/sync/base/command_line_switches.h`, `components/sync/service/sync_auth_manager.{h,cc}`, `components/sync/service/sync_service_impl.cc`, `chrome/browser/sync/sync_service_factory.cc`, `components/sync/base/data_type.{h,cc}`, `components/sync/model/crypto/nigori.cc`, `components/sync/model/crypto/key_derivation_params.cc`, `components/sync/nigori/nigori_sync_bridge_impl.cc`, `components/sync/nigori/cryptographer_impl.cc`, `components/sync/base/passphrase_enums.h`, `components/sync/base/client_tag_hash.cc`, `components/sync/engine/polling_constants.h`, `components/sync/engine/net/sync_server_connection_manager.cc`, `components/history/core/browser/sync/history_data_type_controller.cc`, `components/sync_device_info/local_device_info_provider_impl.cc`, `chrome/browser/sync/prefs/chrome_syncable_prefs_database.cc`, `chrome/browser/sync/chrome_sync_client.cc`, `components/sync/protocol/{sync,entity_specifics,nigori_specifics}.proto`, `chrome/browser/ui/webui/sync_internals/sync_internals_ui.cc`, `content/public/browser/web_authentication_delegate.h`, `chrome/browser/webauthn/chrome_web_authentication_delegate.cc`, `content/browser/webauth/webauth_request_security_checker_impl.cc`, `crypto/unexportable_key.h`, `crypto/aead.h`.

ungoogled-chromium `159.0.8154.112-1` (pinned submodule): `patches/series`, `core/ungoogled-chromium/disable-gaia.patch`, `disable-gcm.patch`, `remove-unused-preferences-fields.patch`, `extra/ungoogled-chromium/remove-uneeded-ui.patch`, `first-run-page.patch`, `flags.gn`.

Brave: `https://github.com/brave/go-sync` (MPL-2.0; `auth/auth.go`, `command/command.go` limits: 500 per GetUpdates, 90 per commit, 50,000 objects, 30,000 history; `command/device_limit.go`: 50 devices) and `https://github.com/brave/brave-core/blob/master/components/sync/service/brave_sync_auth_manager.cc`, `components/sync/service/brave_sync_service_impl.h`, `chromium_src/components/sync/service/sync_service_impl.h`.

Cloudflare docs [V 2026-12-28]: Workers limits `https://developers.cloudflare.com/workers/platform/limits/`; Workers/D1/KV/DO pricing `https://developers.cloudflare.com/workers/platform/pricing/`; DO pricing `https://developers.cloudflare.com/durable-objects/platform/pricing/`; DO limits `https://developers.cloudflare.com/durable-objects/platform/limits/`; D1 pricing `https://developers.cloudflare.com/d1/platform/pricing/`; D1 limits `https://developers.cloudflare.com/d1/platform/limits/`; D1 free-tier enforcement `https://developers.cloudflare.com/changelog/post/2026-09-01-d1-free-tier-limit-enforcement/`; KV `https://developers.cloudflare.com/kv/platform/limits/`; Email Sending on free plan `https://developers.cloudflare.com/changelog/post/2026-11-24-email-sending-workers-free/`, pricing `https://developers.cloudflare.com/email-service/platform/pricing/`; subrequests `https://developers.cloudflare.com/changelog/post/2026-02-11-subrequests-limit/`; Queues free `https://developers.cloudflare.com/changelog/post/2026-02-04-queues-free-plan/`.

Passkey PRF on Windows [U, third-party]: `https://www.corbado.com/blog/passkeys-prf-webauthn`, `https://community.bitwarden.com/t/encryption-prf-via-windows-hello-passkey/94236`, `https://techcommunity.microsoft.com/blog/Windows-ITPro-blog/windows-11-expands-passkey-manager-support/4467572`.

E-mail free tiers [U]: `https://resend.com/docs/knowledge-base/what-is-resend-pricing`, `https://www.brevo.com/resend/`.

Standards: RFC 5869 (HKDF), RFC 9180 (HPKE), RFC 7636 (PKCE), RFC 8252 (native apps OAuth), RFC 9449 (DPoP), W3C WebAuthn Level 3 (PRF extension), CTAP 2.1 `hmac-secret`.

## Appendix: provisioned identity providers

| Provider | Status | Public identifier | Secret |
|---|---|---|---|
| Google (OAuth 2.0 / OIDC, "Web application") | Created 2026-12-28 in Google Cloud project `orbverse`, consent screen External, testing mode | Client ID `318302849844-o3bjvhr1tcrh71g6vsqj0f7qcveokddu.apps.googleusercontent.com` | Client secret held by the owner; goes into Cloudflare Workers secrets (`GOOGLE_CLIENT_SECRET`), never into the repo or chat |

Authorized redirect URIs: `https://accounts.orbverse.in/oauth/google/callback`
(production) and `http://localhost:8787/oauth/google/callback` (local
`wrangler dev`). Scopes: `openid email profile`. Before launch: branding,
privacy policy URL, and Google verification ("Publish app").
