package org.claritylink.android.nav;

import java.util.Arrays;

/** Session-owned gate shared by the adapter thread and the codec worker. */
final class NavigationStreamState {
    private H264StartupQueue queue;
    private long generation;
    private boolean ready;

    synchronized void connect(byte[] config, long next) {
        if (next <= generation) throw new IllegalArgumentException("invalid_stream_epoch");
        H264StartupQueue replacement = new H264StartupQueue(config, next);
        disconnect();
        queue = replacement;
        generation = next;
    }

    synchronized long changeSurface() {
        if (queue == null) return 0;
        if (generation == Long.MAX_VALUE) {
            disconnect();
            return 0;
        }
        ready = false;
        byte[] config = queue.copyCodecConfig();
        try {
            queue.beginStream(config, generation + 1);
            return ++generation;
        } finally { Arrays.fill(config, (byte) 0); }
    }

    synchronized long generation() { return generation; }

    synchronized boolean current(long epoch) {
        return queue != null && generation == epoch;
    }

    synchronized byte[] configFor(long epoch) {
        return current(epoch) ? queue.copyCodecConfig() : null;
    }

    synchronized boolean decoderStarted(long epoch) {
        if (!current(epoch)) return false;
        ready = true;
        return true;
    }

    synchronized void decoderFailed(long epoch) {
        if (!current(epoch)) return;
        ready = false;
        queue.resetForSurface();
    }

    synchronized H264StartupQueue.OfferResult offer(byte[] data, long pts, long epoch) {
        if (!ready) return H264StartupQueue.OfferResult.STALE_GENERATION;
        return queue.offer(data, pts, epoch);
    }

    synchronized H264StartupQueue.Frame poll(long epoch) {
        return ready && current(epoch) ? queue.poll() : null;
    }

    synchronized void disconnect() {
        ready = false;
        if (queue != null) queue.close();
        queue = null;
        // Retain the high-water mark so a delayed producer cannot reuse its epoch.
    }
}
