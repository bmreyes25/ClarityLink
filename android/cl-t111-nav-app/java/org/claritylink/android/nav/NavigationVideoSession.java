package org.claritylink.android.nav;

import android.view.Surface;
import java.util.Arrays;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import org.claritylink.android.Api17SurfaceH264Decoder;

/** Single-worker adapter for already-authorized, clear Annex-B H.264 access units. */
public final class NavigationVideoSession {
    public interface Listener {
        void onRendered(long generation, long presentationTimeUs);
        void onFailure(String reason);
    }

    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    private final Listener listener;
    private volatile H264StartupQueue queue;
    private volatile Api17SurfaceH264Decoder decoder;
    private volatile Surface surface;
    private volatile byte[] codecConfig;
    private volatile int width;
    private volatile int height;
    private volatile long generation;
    private volatile boolean closed;
    private volatile boolean accepting;

    public NavigationVideoSession(Listener listener) { this.listener = listener; }

    /** Starts a stream from its SPS/PPS configuration and current presentation surface. */
    public synchronized void connect(final int width, final int height, byte[] config,
            final Surface surface, final long generation) {
        ensureOpen();
        if (generation <= this.generation || config == null || config.length == 0)
            throw new IllegalArgumentException("invalid_stream_epoch");
        accepting = false;
        this.generation = generation;
        final byte[] ownedConfig = config.clone();
        worker.execute(new Runnable() { public void run() {
            stopDecoder();
            if (queue != null) queue.close();
            if (codecConfig != null) Arrays.fill(codecConfig, (byte) 0);
            NavigationVideoSession.this.width = width;
            NavigationVideoSession.this.height = height;
            NavigationVideoSession.this.codecConfig = ownedConfig;
            NavigationVideoSession.this.surface = surface;
            NavigationVideoSession.this.generation = generation;
            try {
                queue = new H264StartupQueue(ownedConfig, generation);
                if (surface != null && surface.isValid()) decoder = new Api17SurfaceH264Decoder(
                        width, height, surface, generation, ownedConfig);
                accepting = true;
            } catch (RuntimeException failure) { report("decoder_start_failed"); }
        }});
    }

    /** Enqueues a clear access unit. Calls from the authorized media adapter only. */
    public synchronized H264StartupQueue.OfferResult submit(byte[] accessUnit, long ptsUs,
            long frameGeneration) {
        ensureOpen();
        if (!accepting || queue == null) return H264StartupQueue.OfferResult.STALE_GENERATION;
        H264StartupQueue.OfferResult result = queue.offer(accessUnit, ptsUs, frameGeneration);
        if (result == H264StartupQueue.OfferResult.ACCEPTED) {
            worker.execute(new Runnable() { public void run() { drain(); }});
        }
        return result;
    }

    /** Surface loss drops queued dependent frames; a new surface requires a new IDR. */
    public synchronized void surfaceChanged(final Surface nextSurface) {
        if (closed) return;
        if (queue == null || codecConfig == null) { surface = nextSurface; return; }
        final long nextGeneration = generation + 1L;
        generation = nextGeneration;
        accepting = false;
        worker.execute(new Runnable() { public void run() {
            stopDecoder();
            surface = nextSurface;
            try {
                queue.beginStream(codecConfig, nextGeneration);
                if (surface != null && surface.isValid()) decoder = new Api17SurfaceH264Decoder(
                        width, height, surface, generation, codecConfig);
                accepting = true;
            } catch (RuntimeException failure) { report("surface_rebind_failed"); }
        }});
    }

    public synchronized long generation() { return generation; }

    /** Disconnect and release codec, queue, configuration, and worker resources. */
    public synchronized void disconnect() {
        if (closed) return;
        accepting = false;
        worker.execute(new Runnable() { public void run() { cleanup(); }});
    }

    public synchronized void close() {
        if (closed) return;
        closed = true;
        accepting = false;
        worker.execute(new Runnable() { public void run() { cleanup(); }});
        worker.shutdown();
    }

    private void drain() {
        while (!closed && decoder != null && queue != null && surface != null && surface.isValid()) {
            H264StartupQueue.Frame frame = queue.poll();
            if (frame == null) return;
            byte[] bytes = frame.copyAccessUnit();
            try {
                int output = decoder.decode(bytes, frame.presentationTimeUs, frame.generation, 500);
                if (output > 0) notifyRendered(frame.generation, frame.presentationTimeUs);
            } catch (RuntimeException failure) {
                report("decoder_runtime_failed");
                stopDecoder();
                if (queue != null) queue.resetForSurface();
                return;
            } finally { Arrays.fill(bytes, (byte) 0); }
        }
    }

    private void cleanup() {
        stopDecoder();
        if (queue != null) { queue.close(); queue = null; }
        if (codecConfig != null) Arrays.fill(codecConfig, (byte) 0);
        codecConfig = null;
        surface = null;
        width = height = 0;
    }

    private void stopDecoder() {
        Api17SurfaceH264Decoder old = decoder;
        decoder = null;
        if (old != null) old.close();
    }

    private void notifyRendered(long frameGeneration, long ptsUs) {
        if (listener == null) return;
        try { listener.onRendered(frameGeneration, ptsUs); }
        catch (RuntimeException ignored) { /* A client callback cannot own codec cleanup. */ }
    }
    private void report(String reason) {
        if (listener == null) return;
        try { listener.onFailure(reason); }
        catch (RuntimeException ignored) { /* A client callback cannot stop resource release. */ }
    }
    private void ensureOpen() { if (closed) throw new IllegalStateException("navigation_session_closed"); }
}
