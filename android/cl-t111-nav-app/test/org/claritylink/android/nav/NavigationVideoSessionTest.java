package org.claritylink.android.nav;

import static org.claritylink.android.nav.H264StartupQueue.OfferResult.*;

/** Force completion order directly on the production gate, without an Android runtime. */
final class NavigationVideoSessionTest {
    static void run(byte[] config, byte[] idr, byte[] predictive) {
        NavigationStreamState state = new NavigationStreamState();
        state.connect(config, 1);
        check(state.offer(idr, 1, 1) == STALE_GENERATION, "startup pending");
        check(state.changeSurface() == 2, "loss before startup");
        check(!state.decoderStarted(1) && state.configFor(1) == null, "obsolete startup");
        check(state.offer(idr, 2, 2) == STALE_GENERATION, "absent surface");
        check(state.changeSurface() == 3 && state.decoderStarted(3), "replacement ready");
        check(state.offer(predictive, 3, 3) == WAITING_FOR_IDR, "new sync required");
        check(state.offer(idr, 4, 3) == ACCEPTED, "queue first picture");
        check(state.changeSurface() == 4 && state.poll(3) == null, "cancel pending drain");
        check(state.decoderStarted(4) && state.poll(4) == null, "no replay");
        state.decoderFailed(3);
        check(state.offer(idr, 5, 4) == ACCEPTED, "obsolete failure isolated");
        check(state.poll(3) == null && state.poll(4).generation == 4, "worker fenced");
        state.decoderFailed(4);
        check(state.offer(idr, 6, 4) == STALE_GENERATION, "failed decoder closed");
        state.connect(config, 5);
        state.disconnect();
        check(!state.decoderStarted(5) && state.changeSurface() == 0, "withdraw during startup");
        check(state.configFor(5) == null && state.poll(5) == null, "withdraw cleared state");
        try {
            state.connect(config, 5);
            throw new AssertionError("epoch reused");
        } catch (IllegalArgumentException expected) { /* retained high-water mark */ }
        state.connect(config, 6);
        state.connect(config, 7);
        check(!state.decoderStarted(6) && state.decoderStarted(7), "latest connect wins");
        state.connect(config, Long.MAX_VALUE);
        check(state.changeSurface() == 0 && !state.current(Long.MAX_VALUE), "overflow closes");
        System.out.println("Navigation stream lifecycle passed");
    }

    private static void check(boolean ok, String reason) {
        if (!ok) throw new AssertionError(reason);
    }
}
