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
    private final NavigationStreamState state = new NavigationStreamState();
    // Codec and bound Surface are accessed exclusively by the serial worker.
    private Api17SurfaceH264Decoder decoder;
    private Surface surface;
    private int width;
    private int height;
    private boolean closed;

    public NavigationVideoSession(Listener listener) { this.listener = listener; }

    public synchronized void connect(int width, int height, byte[] config,
            Surface surface, long generation) {
        ensureOpen();
        state.connect(config, generation);
        this.width = width;
        this.height = height;
        bind(surface, generation, width, height);
    }

    public synchronized H264StartupQueue.OfferResult submit(byte[] accessUnit, long ptsUs,
            final long frameGeneration) {
        ensureOpen();
        H264StartupQueue.OfferResult result = state.offer(accessUnit, ptsUs, frameGeneration);
        if (result == H264StartupQueue.OfferResult.ACCEPTED) {
            worker.execute(new Runnable() { public void run() { drain(frameGeneration); }});
        }
        return result;
    }

    public synchronized void surfaceChanged(Surface nextSurface) {
        if (closed) return;
        long epoch = state.changeSurface();
        if (epoch != 0) bind(nextSurface, epoch, width, height);
        else if (state.generation() == Long.MAX_VALUE) releaseAsync();
    }

    private void bind(final Surface target, final long epoch, final int w, final int h) {
        worker.execute(new Runnable() { public void run() {
            stopDecoder();
            if (target == null || !target.isValid()) return;
            byte[] config = state.configFor(epoch);
            if (config == null) return;
            try {
                decoder = new Api17SurfaceH264Decoder(w, h, target, epoch, config);
                surface = target;
                if (!state.decoderStarted(epoch)) stopDecoder();
            } catch (RuntimeException failure) {
                if (state.current(epoch)) report("decoder_start_failed");
            } finally { Arrays.fill(config, (byte) 0); }
        }});
    }

    public long generation() { return state.generation(); }

    public synchronized void disconnect() {
        if (closed) return;
        state.disconnect();
        releaseAsync();
    }

    private void releaseAsync() {
        worker.execute(new Runnable() { public void run() { stopDecoder(); }});
    }

    public synchronized void close() {
        if (closed) return;
        disconnect();
        closed = true;
        worker.shutdown();
    }

    private void drain(long epoch) {
        while (decoder != null) {
            H264StartupQueue.Frame frame = state.poll(epoch);
            if (frame == null) return;
            if (!surface.isValid()) {
                state.decoderFailed(epoch);
                stopDecoder();
                return;
            }
            byte[] bytes = frame.copyAccessUnit();
            try {
                int output = decoder.decode(bytes, frame.presentationTimeUs, epoch, 500);
                if (output > 0 && state.current(epoch)) notifyRendered(epoch, frame.presentationTimeUs);
            } catch (RuntimeException failure) {
                state.decoderFailed(epoch);
                stopDecoder();
                if (state.current(epoch)) report("decoder_runtime_failed");
                return;
            } finally { Arrays.fill(bytes, (byte) 0); }
        }
    }

    private void stopDecoder() {
        Api17SurfaceH264Decoder old = decoder;
        decoder = null;
        surface = null;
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
