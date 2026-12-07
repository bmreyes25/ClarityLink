# Publication hook root audit

Campaign 37 was verified using its explicit USB repository path: branch `codex/cl-t111-genuine-media-integration-37`, PR 191, stacked base `codex/cl-t111-comparative-jmcs-36a`. The verifier returned `REMOTE_VERIFIED`, SHA `9f8013d3fbf87a2a101b8f9608de43240c2590ae`, zero uncommitted source paths, and zero unpublished commits.

The actual Stop hook invocation cwd and Git root were the internal Honda negotiation worktree on branch `codex/cl-t111-receiver-integration-35`, not the USB Campaign 37 worktree. Postflight returned `NO_ACTIVE_TASK` with one untracked pending path: `step-reports/CL-T111-GENUINE-MEDIA-INTEGRATION-37.md`. The verifier there returned `LOCAL_CHANGES_PENDING` with count 1. This differs from Campaign 37's clean USB tree. The hook gave generic advice to retry publication, while the checkpoint tool correctly rejected a clean explicit scope with `explicit scope has no changes`.

The hook now distinguishes task-owned changes, unowned dirty paths, unpublished commits, branch or SHA mismatch, absent/unavailable remote branch or PR, and authentication failure. It accepts `REMOTE_VERIFIED` only from the verifier. Unowned changes are preserved and reported without retry instructions. Eight focused hook tests pass.

Hosted run 47554632679 for `CL-R12 API 17 runtime recovery` ended `startup_failure` with zero jobs and no retrievable log. Repository Actions are enabled with selected actions; no self-hosted runners are registered. The billing usage endpoint returned HTTP 404. Available evidence places failure before job provisioning; no application test job ran. GitHub's accessible API does not expose the precise infrastructure or billing cause.
