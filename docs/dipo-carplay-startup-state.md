# DiPO factory CarPlay startup state

Static-analysis notes on the "radio's own CarPlay" state that the receiver
reads out of the factory `DiPO.exe` (the value logged as *"the radio's own
CarPlay is at N"*, and read by `begin()` in `src/quiet.h`).

These are component/symbol names and state semantics only — nothing from any
car. Addresses are for the supported **`4971FD1F`** build; the **meanings are
the same across builds**, only the addresses move (see *Per-build* below).

## The state byte

`DiPO.exe` keeps a small `DiPOAppController` state for its own CarPlay startup.
On `4971FD1F` it lives at **`0xD0394`**, with a paired word at **`0xD0390`**
(the "session" field in CarPlay-Core terms). Every write to `0xD0394` is in
`DiPOAppController.cpp`:

| `0xD0394` | meaning | set by |
| --- | --- | --- |
| **0** | idle / not started | app init; restored on the CarPlay stop/teardown path |
| **1** | the factory has begun launching its **own** CarPlay for the plugged device | `notifyiPodIconSelected`, result `UIDIPO_LAUNCH_RESULT_AUTH_CARPLAY_DEVICE` (and the `notifyConnectCarPlayPreferredDevice` path); only set if it was 0 |
| **2** | DiPO has initialized its **own** iAP2 / firewall path | `noitfyInitializeEvent`, after `DIPO_FIREWALL_STATUS_DONE` → `DIPO_FIREWALL_STATUS_IAP2` and the CarPlay `NotifyApplicationStateEvent` |
| **3** | CarPlay auth completed | `completeCarPlayAuth` (guarded by `0xD0390` == 2) |
| **4** | CarPlay ended / torn down | stop path (guarded by the "no phone" flag at `0xC2AD8` == 0); also sets `0xD0390` = 5 |

`0xD0390` moves in step with it: **2 → 3** at auth-complete, **→ 5** at
teardown. So `0xD0390` / `0xD0394` are effectively a pair.

## How it maps to observed behaviour

- **state 1 → 4 after a few seconds** (seen on the cable in #30): the factory
  *began* launching CarPlay but never reached **3** (auth complete), then ended.
- **stuck at 2** (seen in #59): DiPO brought up its **own** iAP2 path, but the
  phone was never handed onto the cable's IP / Bonjour network, so it never
  progressed to auth.

Because any non-zero value currently counts as "the radio has begun by itself"
in `begin()`, it may be worth distinguishing these: **1** (the factory is
genuinely launching CarPlay for the device) is a different signal from **2**
(DiPO only initialised its own transport) — see #59.

## Per-build

The **semantics above are build-independent**; the **addresses are not**. The
`0xD0394` / `0xD0390` / `0xC2AD8` values are the `4971FD1F` locations. Other
DiPO builds keep the same state machine at shifted addresses (e.g. the
`0x0F5D5C05` globals in #47/#61 are the same roles, shifted). The CarPlay-Core
checksum/offset tables remain the source of truth for per-build addresses.

---
*Derived from static analysis of the supported `4971FD1F` `DiPO.exe`
(`DiPOAppController`), symbol names and state semantics only. No files from any
vehicle are included.*
