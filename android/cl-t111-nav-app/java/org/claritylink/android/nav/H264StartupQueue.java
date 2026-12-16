package org.claritylink.android.nav;

import java.util.ArrayDeque;
import java.util.Arrays;

/**
 * Bounded Annex-B access-unit gate for one navigation stream generation.
 * This class owns no receiver protocol or authentication state. Its caller may
 * offer only already-authorized, clear H.264 access units.
 */
public final class H264StartupQueue {
    public static final int MAX_ACCESS_UNIT_BYTES = 2 * 1024 * 1024;
    public static final int MAX_CODEC_CONFIG_BYTES = 64 * 1024;
    public static final int DEFAULT_MAX_FRAMES = 4;
    public static final int DEFAULT_MAX_BYTES = 4 * 1024 * 1024;
    private static final int MAX_NAL_UNITS = 256;

    public enum OfferResult {
        ACCEPTED,
        WAITING_FOR_IDR,
        GOP_DROPPED_NEED_IDR,
        STALE_GENERATION,
        NON_MONOTONIC_TIMESTAMP,
        MALFORMED_ACCESS_UNIT,
        CLOSED
    }

    public static final class Frame {
        public final long generation;
        public final long presentationTimeUs;
        public final boolean idr;
        private final byte[] bytes;

        private Frame(long generation, long presentationTimeUs, boolean idr, byte[] bytes) {
            this.generation = generation;
            this.presentationTimeUs = presentationTimeUs;
            this.idr = idr;
            this.bytes = bytes;
        }

        public int sizeBytes() { return bytes.length; }
        public byte[] copyAccessUnit() { return bytes.clone(); }
    }

    private final int maxFrames;
    private final int maxBytes;
    private final ArrayDeque<Frame> frames = new ArrayDeque<Frame>();
    private byte[] codecConfig;
    private long generation;
    private long lastInputPtsUs = -1L;
    private int queuedBytes;
    private boolean synchronizedToIdr;
    private boolean closed;

    public H264StartupQueue(byte[] config, long generation) {
        this(config, generation, DEFAULT_MAX_FRAMES, DEFAULT_MAX_BYTES);
    }

    public H264StartupQueue(byte[] config, long generation, int maxFrames, int maxBytes) {
        if (generation <= 0L || maxFrames < 1 || maxFrames > 64 ||
                maxBytes < 1 || maxBytes > 16 * 1024 * 1024) {
            throw new IllegalArgumentException("invalid_queue_bounds_or_generation");
        }
        validateCodecConfig(config);
        this.codecConfig = config.clone();
        this.generation = generation;
        this.maxFrames = maxFrames;
        this.maxBytes = maxBytes;
    }

    /**
     * Offers one Annex-B access unit. Predictive frames are rejected until an
     * IDR arrives. Queue overflow discards the whole pending GOP and waits for
     * a new IDR so dependent frames are never decoded against a gap.
     */
    public synchronized OfferResult offer(byte[] accessUnit, long presentationTimeUs,
            long frameGeneration) {
        if (closed) return OfferResult.CLOSED;
        if (frameGeneration != generation) return OfferResult.STALE_GENERATION;
        if (presentationTimeUs < 0L || presentationTimeUs <= lastInputPtsUs)
            return OfferResult.NON_MONOTONIC_TIMESTAMP;
        NalSummary summary = inspect(accessUnit);
        if (summary == null || !summary.hasVcl ||
                (summary.hasIdr && summary.hasNonIdrVcl)) {
            return OfferResult.MALFORMED_ACCESS_UNIT;
        }
        lastInputPtsUs = presentationTimeUs;
        if (summary.hasIdr) {
            clearFrames();
            synchronizedToIdr = true;
        } else if (!synchronizedToIdr) {
            return OfferResult.WAITING_FOR_IDR;
        }
        if (accessUnit.length > maxBytes || frames.size() >= maxFrames ||
                (long) queuedBytes + accessUnit.length > maxBytes) {
            clearFrames();
            synchronizedToIdr = false;
            return OfferResult.GOP_DROPPED_NEED_IDR;
        }
        byte[] owned = accessUnit.clone();
        frames.addLast(new Frame(generation, presentationTimeUs, summary.hasIdr, owned));
        queuedBytes += owned.length;
        return OfferResult.ACCEPTED;
    }

    /** Removes the oldest queued frame for the single decoder worker. */
    public synchronized Frame poll() {
        if (closed) return null;
        Frame frame = frames.pollFirst();
        if (frame != null) queuedBytes -= frame.sizeBytes();
        return frame;
    }

    /** A recreated Surface must start from a fresh IDR. */
    public synchronized void resetForSurface() {
        if (closed) return;
        clearFrames();
        synchronizedToIdr = false;
    }

    /** Starts a new stream epoch; old generations cannot be reused. */
    public synchronized void beginStream(byte[] config, long newGeneration) {
        ensureOpen();
        if (newGeneration <= generation)
            throw new IllegalArgumentException("non_monotonic_stream_generation");
        validateCodecConfig(config);
        clearFrames();
        Arrays.fill(codecConfig, (byte) 0);
        codecConfig = config.clone();
        generation = newGeneration;
        lastInputPtsUs = -1L;
        synchronizedToIdr = false;
    }

    public synchronized byte[] copyCodecConfig() {
        ensureOpen();
        return codecConfig.clone();
    }

    public synchronized int size() { return frames.size(); }
    public synchronized int queuedBytes() { return queuedBytes; }
    public synchronized int maxFrames() { return maxFrames; }
    public synchronized int maxBytes() { return maxBytes; }
    public synchronized long generation() { return generation; }
    public synchronized boolean needsIdr() { return !synchronizedToIdr; }
    public synchronized boolean isClosed() { return closed; }

    /** Drops frames and codec configuration; idempotent and safe after disconnect. */
    public synchronized void close() {
        if (closed) return;
        clearFrames();
        Arrays.fill(codecConfig, (byte) 0);
        codecConfig = new byte[0];
        generation = 0L;
        lastInputPtsUs = -1L;
        synchronizedToIdr = false;
        closed = true;
    }

    private void ensureOpen() {
        if (closed) throw new IllegalStateException("startup_queue_closed");
    }

    private void clearFrames() {
        for (Frame frame : frames) Arrays.fill(frame.bytes, (byte) 0);
        frames.clear();
        queuedBytes = 0;
    }

    private static void validateCodecConfig(byte[] config) {
        if (config == null || config.length < 8 || config.length > MAX_CODEC_CONFIG_BYTES)
            throw new IllegalArgumentException("invalid_codec_config_bounds");
        NalSummary summary = inspect(config);
        if (summary == null || !summary.hasSps || !summary.hasPps)
            throw new IllegalArgumentException("codec_config_requires_sps_and_pps");
    }

    private static NalSummary inspect(byte[] data) {
        if (data == null || data.length < 5 || data.length > MAX_ACCESS_UNIT_BYTES ||
                startCodeLength(data, 0) == 0) return null;
        NalSummary summary = new NalSummary();
        int position = 0;
        int nalCount = 0;
        while (position < data.length) {
            int start = findStartCode(data, position);
            if (start < 0) break;
            int prefix = startCodeLength(data, start);
            int nalStart = start + prefix;
            if (nalStart >= data.length || ++nalCount > MAX_NAL_UNITS) return null;
            int type = data[nalStart] & 31;
            if (type == 0 || type > 23 || type == 2 || type == 3 || type == 4) return null;
            if (type == 7) summary.hasSps = true;
            else if (type == 8) summary.hasPps = true;
            else if (type == 5) { summary.hasVcl = true; summary.hasIdr = true; }
            else if (type == 1) { summary.hasVcl = true; summary.hasNonIdrVcl = true; }
            position = nalStart + 1;
        }
        return nalCount == 0 ? null : summary;
    }

    private static int findStartCode(byte[] data, int from) {
        for (int i = from; i + 3 <= data.length; i++) {
            if (data[i] != 0 || data[i + 1] != 0) continue;
            if (data[i + 2] == 1) return i;
            if (i + 4 <= data.length && data[i + 2] == 0 && data[i + 3] == 1) return i;
        }
        return -1;
    }

    private static int startCodeLength(byte[] data, int position) {
        if (position < 0 || position + 3 > data.length || data[position] != 0 || data[position + 1] != 0)
            return 0;
        if (data[position + 2] == 1) return 3;
        return position + 4 <= data.length && data[position + 2] == 0 && data[position + 3] == 1 ? 4 : 0;
    }

    private static final class NalSummary {
        boolean hasSps;
        boolean hasPps;
        boolean hasVcl;
        boolean hasIdr;
        boolean hasNonIdrVcl;
    }
}
