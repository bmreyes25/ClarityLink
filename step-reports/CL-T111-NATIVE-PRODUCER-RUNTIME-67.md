# CL-T111-NATIVE-PRODUCER-RUNTIME-67 — API17 ARM producer execution

## Question → method → observation → conclusion → next action

**Question →** Does the published API17 ARMv7 native companion execute the
complete project-owned secondary-display producer path from its built shared
library, including initialization, lab descriptor creation, advertisement,
capability withdrawal, session replacement and cleanup?

**Method →** Reuse `arm_info_harness.c`'s existing synthetic retaining CF
callbacks and owner-state fixture. Link its focused producer entry against the
built `libcl_jmcs_native_41_proof.so`; run the ARM PIE probe on the existing
Android 4.2.2/API17 `armeabi-v7a` AVD. The test refuses an unspecified runtime
and checks the exact API and ABI before pushing two files to a unique
`/data/local/tmp` directory. It removes that directory on completion. The AVD
was started read-only and stopped after the run.

**Initial observation →** The first execution terminated with SIGILL before
the producer test marker. Disassembly identified NEON instructions emitted by
the build's `-mfpu=neon` setting. The AVD reports ARMv7 and VFP features but no
NEON. The proof artifact already advertised VFPv3-D16, so enabling NEON was an
unnecessary and inconsistent build assumption.

**Correction and observation →** The companion and probe now target ARMv7
softfp with VFPv3-D16 and no NEON requirement. The same built shared library
then loaded through API17 Bionic and executed the existing producer fixture.
The fixture verifies the four lab descriptor fields (`type=111`, distinct
canonical UUID, and 800×480 lab logical geometry); a two-entry advertisement;
the exact original primary descriptor and source array remain unchanged;
withdrawn capability rejects another augmented advertisement; explicit
withdrawal and end-session release owned descriptor state; replacement session
generation succeeds and the stale generation is rejected; final dynamic object
count and ownership errors are zero. The companion's existing fail-closed
bridge call and `dlclose` also pass.

**Conclusion →** The complete project-owned lab producer path executes from the
compiled API17 ARMv7 shared companion in an Android 4.2.2/API17 ARM runtime.
The implementation and its lifecycle are now runtime-verified in that exact
scope. Inputs and callbacks are controlled lab fixtures; this is not a JMCS
call site, original receiver output, Honda descriptor semantics, or production
authorization. The production numerical checkpoint remains **0.0.1.16**;
production Step 2 and receiver Steps 3–4 remain open.

## Implementation and verification

- Reused the native companion, receiver display state, owner-context copy path,
  and existing synthetic CF callback fixture. No new receiver simulator or
  factory interface was added.
- Extended the fixture to inspect all four generated lab descriptor values,
  preserve primary identity, reject publication after accepted capability is
  withdrawn, replace the session with a newer generation, reject stale use,
  and check owned object cleanup.
- Extended the built ARM shared-object proof to include a PIE runtime probe
  whose producer calls remain undefined imports resolved from the companion
  DSO. This confirms the test executes the built artifact rather than a second
  static copy of its implementation.
- Corrected the target FPU selection after the actual SIGILL. The previous
  NEON setting generated instructions unsupported by the existing API17 ARM
  AVD. VFPv3-D16 matches the artifact's published attributes and is sufficient
  for this integer-oriented producer implementation.
- Focused regression group: **9 passed** with NDK r23c, including host
  CoreFoundation sanitizer coverage, ARM Unicorn execution, ARM/API17 ELF
  checks, and the compiled-library test on the API17 ARM emulator.

## Evidence boundary and next action

This result establishes implementation and execution of the project-owned lab
producer only. It does not establish a compatible initialized JMCS interface,
receiver-owned production primary/session inputs, authoritative descriptor
construction or serialization rules, genuine receiver-generated advertisement,
iPhone acceptance, or vehicle output. `safeForHonda() == false`; factory
software and authentication were not accessed or changed.

No further independent lab experiment would materially advance production
feasibility: remaining requirements are a supported receiver integration
contract, not untested behavior in this producer. Keep the implementation
available and production-disabled. Resume production integration only if an
authorized initialized-receiver interface becomes available; do not begin a
new manufacturer-source acquisition campaign.
