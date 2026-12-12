package org.claritylink.android;

import android.content.Context;
import android.graphics.SurfaceTexture;
import android.view.TextureView;
import android.view.Surface;
import android.view.View;
import android.os.Looper;

/**
 * Host-supplied API 17 video target. The caller must place this View inside an
 * authorized, hardware-accelerated host hierarchy; this class does not obtain
 * a window, display, or Mitsubishi-private capability.
 *
 * The callback borrows the Surface until onSurfaceChanged(generation, null)
 * returns. A decoder owner must synchronously stop/release its use before that
 * callback returns. This object owns and releases the Surface wrapper and
 * returns true from onSurfaceTextureDestroyed so the framework owns texture
 * destruction. It never reports that submission means visible scanout.
 */
public final class TextureViewVideoOutput extends TextureView
        implements TextureView.SurfaceTextureListener {
    public interface Listener {
        void onSurfaceChanged(long generation, Surface surface,
                              int viewWidth, int viewHeight);
        void onOutputFault(long generation, String reason);
    }

    private final Listener listener;
    private long lastGeneration;
    private long activeGeneration;
    private Surface codecSurface;
    private boolean closed;

    public TextureViewVideoOutput(Context context, Listener listener) {
        super(context);
        if (listener == null) throw new IllegalArgumentException("listener required");
        this.listener = listener;
        setOpaque(true);
        setSurfaceTextureListener(this);
    }

    /** Starts a new monotonically increasing output generation. UI thread only. */
    public boolean activate(long generation) {
        requireMainThread();
        if (closed || generation <= lastGeneration) return false;
        if (activeGeneration > 0) withdraw(activeGeneration);
        lastGeneration = generation;
        activeGeneration = generation;
        if (getWindowToken() != null && !isHardwareAccelerated()) {
            activeGeneration = 0;
            fault(generation, "TextureView requires a hardware-accelerated host window");
            return false;
        }
        setVisibility(View.VISIBLE);
        if (isAvailable()) publishSurface(getSurfaceTexture(), generation,
                getWidth(), getHeight());
        return !closed && activeGeneration == generation;
    }

    /** Withdraws only the current generation and hides the last decoded image. */
    public void withdraw(long generation) {
        requireMainThread();
        if (closed || generation == 0 || activeGeneration != generation) return;
        long old = activeGeneration;
        activeGeneration = 0;
        setVisibility(View.INVISIBLE);
        releaseOutput(old);
    }

    /** Permanently detaches this adapter; safe to call repeatedly on UI thread. */
    public void close() {
        requireMainThread();
        if (closed) return;
        long old = activeGeneration;
        activeGeneration = 0;
        closed = true;
        setVisibility(View.INVISIBLE);
        releaseOutput(old);
        setSurfaceTextureListener(null);
    }

    public void onSurfaceTextureAvailable(SurfaceTexture texture, int width, int height) {
        if (!closed && activeGeneration > 0)
            publishSurface(texture, activeGeneration, width, height);
    }

    public void onSurfaceTextureSizeChanged(SurfaceTexture texture, int width, int height) {
        if (!closed && activeGeneration > 0 && codecSurface != null)
            notifySurface(activeGeneration, codecSurface, width, height);
    }

    public boolean onSurfaceTextureDestroyed(SurfaceTexture texture) {
        long old = activeGeneration;
        activeGeneration = 0;
        releaseOutput(old);
        return true;
    }

    public void onSurfaceTextureUpdated(SurfaceTexture texture) { }

    @Override protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        if (!isHardwareAccelerated()) {
            long generation = activeGeneration;
            activeGeneration = 0;
            releaseOutput(generation);
            if (!closed && generation > 0)
                fault(generation, "TextureView requires a hardware-accelerated host window");
        }
    }

    private void publishSurface(SurfaceTexture texture, long generation,
                                int width, int height) {
        if (texture == null || generation == 0 || generation != activeGeneration || closed)
            return;
        Surface replacement;
        try {
            replacement = new Surface(texture);
        } catch (RuntimeException failure) {
            activeGeneration = 0;
            releaseOutput(generation);
            fault(generation, failure.getClass().getName());
            return;
        }
        releaseOutput(generation);
        // The synchronous withdrawal callback may close this output, withdraw
        // its generation, or activate a replacement generation reentrantly.
        // Do not publish a wrapper created for a lifecycle that no longer owns
        // this TextureView; it has not been handed to a listener yet.
        if (closed || generation != activeGeneration || getSurfaceTexture() != texture) {
            replacement.release();
            return;
        }
        codecSurface = replacement;
        notifySurface(generation, replacement, width, height);
    }

    private void releaseOutput(long generation) {
        Surface old = codecSurface;
        codecSurface = null;
        if (old == null) return;
        try {
            notifySurface(generation, null, 0, 0);
        } finally {
            old.release();
        }
    }

    private void notifySurface(long generation, Surface surface, int width, int height) {
        try {
            listener.onSurfaceChanged(generation, surface, width, height);
        } catch (RuntimeException failure) {
            if (surface != null && generation == activeGeneration) {
                activeGeneration = 0;
                releaseOutput(generation);
            }
            fault(generation, failure.getClass().getName());
        }
    }

    private void fault(long generation, String reason) {
        try { listener.onOutputFault(generation, reason); }
        catch (RuntimeException ignored) { /* Host callbacks cannot own cleanup. */ }
    }

    private static void requireMainThread() {
        if (Looper.myLooper() != Looper.getMainLooper())
            throw new IllegalStateException("TextureView lifecycle must run on the UI thread");
    }
}
