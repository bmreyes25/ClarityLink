# One-time owner scope override

The owner explicitly authorizes an offline feasibility port of the CivicAltScreen source tree into this experimental branch, including its receiver interposer, Type111 decryptor, Xposed display and metadata hooks, deployment scripts, and optional persistence script. This is a one-time branch scope; it does not amend the repository's standing policy.

This authorization covers source adaptation, host builds, static analysis of already archived Clarity artifacts, and disposable emulator tests. It does not authorize installing or running the hook on a Clarity, changing a vehicle head unit, testing with a live iPhone, or making a driving or factory warning/control claim. No such operation is part of this feasibility checkpoint.

The owner reports written permission from the CivicAltScreen author. Attribution is retained. Exact terms for modification and public redistribution have not been independently reviewed, so this branch remains a local review artifact unless those terms are confirmed. The CivicAltScreen source is pinned at `4d1bb75508142f1fbaed76ca6445208072f3cb56`.

The target profile is the archived 2018 Clarity Touring HMCTRT platform, Android 4.2.2/API 17/ARMv7, firmware `1.F1A2.45`. Generated offsets and firmware fingerprints stay in ignored build output; they are never staged. `safeForHonda()` remains false.
