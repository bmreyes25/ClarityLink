package org.claritylink.android;

import android.Manifest;
import android.content.Context;
import android.content.pm.PackageManager;
import android.graphics.PixelFormat;
import android.hardware.display.DisplayManager;
import android.os.Handler;
import android.os.Looper;
import android.view.Display;
import android.view.Gravity;
import android.view.Surface;
import android.view.WindowManager;
import android.widget.FrameLayout;

/**
 * Owns a display-specific WindowManager window independently of an Activity.
 *
 * The display-context and window-owner pattern is adapted with permission from
 * Alex Potter's alexpotv/Clusters display-host work, reviewed at
 * https://github.com/alexpotv/Clusters/tree/2b9844e4c174df281de99e8e084ae7ee52ad1f61.
 * ClarityLink reuses its existing TextureViewVideoOutput and does not import
 * Clusters telemetry, Binder transactions, or installation behavior. Civic
 * warning behavior reported by the developer is not verified for the Clarity.
 *
 * This host is deliberately fail-closed: the current warning policy always
 * rejects Honda admission. It is not a lab bypass or evidence of scanout.
 */
public final class IndependentDisplayWindowHost implements DisplayManager.DisplayListener {
    public interface Listener {
        void state(DisplayPolicy.Admission state);
        void error(String operation, String exceptionType);
    }

    private final Listener listener;
    private final Handler mainHandler = new Handler(Looper.getMainLooper());
    private DisplayManager displayManager;
    private WindowManager windowManager;
    private FrameLayout root;
    private TextureViewVideoOutput output;
    private int targetDisplayId = -1;
    private long generation;
    private boolean closing;

    public IndependentDisplayWindowHost(Listener listener) {
        if (listener == null) throw new IllegalArgumentException("listener required");
        this.listener = listener;
    }

    /**
     * Adds one non-focusable video window to the exact selected display. The
     * caller's Surface listener remains the existing MediaCodec/JNI boundary.
     *
     * @return true only after WindowManager.addView accepts the window and the
     *         TextureView activates for this generation.
     */
    public boolean show(Context context, Display display, long requestedGeneration,
                        DisplayPolicy.WarningVisibilityPolicy warningPolicy,
                        DisplayPolicy.Layout layout,
                        TextureViewVideoOutput.Listener videoListener) {
        requireMainThread();
        close();
        if (context == null || display == null || !display.isValid() || requestedGeneration <= 0 ||
                warningPolicy == null || layout == null || layout.testOnly || videoListener == null) {
            state(DisplayPolicy.Admission.FAULTED);
            return false;
        }

        state(DisplayPolicy.Admission.DISPLAY_ENUMERATED);
        // Keep the safety decision ahead of every WindowManager operation.
        if (!warningPolicy.safeForHonda()) {
            state(DisplayPolicy.Admission.BLOCKED_HONDA_SAFETY);
            return false;
        }
        if (context.checkCallingOrSelfPermission(Manifest.permission.SYSTEM_ALERT_WINDOW) !=
                PackageManager.PERMISSION_GRANTED) {
            state(DisplayPolicy.Admission.WINDOW_REJECTED);
            error("overlay-permission", "SecurityException");
            return false;
        }

        try {
            displayManager = (DisplayManager) context.getSystemService(Context.DISPLAY_SERVICE);
            if (displayManager == null || displayManager.getDisplay(display.getDisplayId()) == null ||
                    !displayManager.getDisplay(display.getDisplayId()).isValid()) {
                throw new IllegalStateException("selected display is no longer available");
            }
            Context displayContext = context.createDisplayContext(display);
            windowManager = (WindowManager) displayContext.getSystemService(Context.WINDOW_SERVICE);
            if (windowManager == null) throw new IllegalStateException("WindowManager unavailable");
            targetDisplayId = display.getDisplayId();
            generation = requestedGeneration;
            displayManager.registerDisplayListener(this, mainHandler);
            state(DisplayPolicy.Admission.DISPLAY_CONTEXT_READY);

            root = new FrameLayout(displayContext);
            output = new TextureViewVideoOutput(displayContext, new OutputListener(
                    requestedGeneration, videoListener));
            output.setRotation(layout.rotation);
            root.addView(output, new FrameLayout.LayoutParams(
                    layout.width, layout.height, Gravity.TOP | Gravity.LEFT));
            state(DisplayPolicy.Admission.WINDOW_CONSTRUCTED);

            WindowManager.LayoutParams params = layoutParams(layout);
            state(DisplayPolicy.Admission.WINDOW_ADMISSION_REQUESTED);
            windowManager.addView(root, params);
            if (!output.activate(requestedGeneration)) {
                close();
                state(DisplayPolicy.Admission.WINDOW_REJECTED);
                return false;
            }
            return true;
        } catch (RuntimeException failure) {
            close();
            state(DisplayPolicy.Admission.WINDOW_REJECTED);
            error("independent-window-admission", failure.getClass().getName());
            return false;
        }
    }

    /** Withdraws decoder use before removing the root window. Safe to repeat. */
    public void close() {
        requireMainThread();
        if (closing) return;
        closing = true;
        DisplayManager oldManager = displayManager;
        WindowManager oldWindowManager = windowManager;
        FrameLayout oldRoot = root;
        TextureViewVideoOutput oldOutput = output;
        displayManager = null;
        windowManager = null;
        root = null;
        output = null;
        targetDisplayId = -1;
        generation = 0;

        if (oldManager != null) {
            try { oldManager.unregisterDisplayListener(this); }
            catch (RuntimeException failure) { error("display-listener-unregister", failure.getClass().getName()); }
        }
        try {
            if (oldOutput != null) oldOutput.close();
        } catch (RuntimeException failure) {
            error("texture-output-close", failure.getClass().getName());
        }
        try {
            if (oldRoot != null && oldWindowManager != null) {
                state(DisplayPolicy.Admission.DISMISS_REQUESTED);
                oldWindowManager.removeViewImmediate(oldRoot);
            }
        } catch (RuntimeException failure) {
            error("window-remove", failure.getClass().getName());
        } finally {
            closing = false;
        }
    }

    static WindowManager.LayoutParams layoutParams(DisplayPolicy.Layout layout) {
        WindowManager.LayoutParams params = new WindowManager.LayoutParams();
        params.width = layout.width;
        params.height = layout.height;
        params.x = layout.x;
        params.y = layout.y;
        params.gravity = Gravity.TOP | Gravity.LEFT;
        params.type = WindowManager.LayoutParams.TYPE_SYSTEM_OVERLAY;
        params.flags = WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE |
                WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN |
                WindowManager.LayoutParams.FLAG_HARDWARE_ACCELERATED;
        params.format = PixelFormat.TRANSLUCENT;
        return params;
    }

    private final class OutputListener implements TextureViewVideoOutput.Listener {
        private final long outputGeneration;
        private final TextureViewVideoOutput.Listener delegate;
        OutputListener(long outputGeneration, TextureViewVideoOutput.Listener delegate) {
            this.outputGeneration = outputGeneration;
            this.delegate = delegate;
        }
        public void onSurfaceChanged(long eventGeneration, Surface surface, int width, int height) {
            if (!shouldForwardOutputSurface(eventGeneration, outputGeneration,
                    generation, closing, surface == null)) return;
            try {
                if (surface != null) {
                    state(DisplayPolicy.Admission.SURFACE_CREATED);
                    // State listeners are synchronous and may close this host.
                    // Revalidate before forwarding the Surface after that callback.
                    if (!shouldForwardOutputSurface(eventGeneration, outputGeneration,
                            generation, closing, false)) return;
                }
                delegate.onSurfaceChanged(eventGeneration, surface, width, height);
            } catch (RuntimeException failure) {
                error("media-surface-callback", failure.getClass().getName());
                throw failure;
            }
        }
        public void onOutputFault(long eventGeneration, String reason) {
            if (shouldForwardOutputFault(eventGeneration, outputGeneration, generation, closing))
                delegate.onOutputFault(eventGeneration, reason);
        }
    }

    static boolean shouldForwardOutputSurface(long eventGeneration, long outputGeneration,
                                             long activeGeneration, boolean closing,
                                             boolean surfaceIsNull) {
        return eventGeneration == outputGeneration &&
                (activeGeneration == outputGeneration || (closing && surfaceIsNull));
    }

    static boolean shouldForwardOutputFault(long eventGeneration, long outputGeneration,
                                            long activeGeneration, boolean closing) {
        return !closing && eventGeneration == outputGeneration &&
                activeGeneration == outputGeneration;
    }

    public void onDisplayAdded(int id) { }

    public void onDisplayRemoved(int id) {
        if (id == targetDisplayId) withdrawInvalidDisplay();
    }

    public void onDisplayChanged(int id) {
        if (id == targetDisplayId) withdrawInvalidDisplay();
    }

    private void withdrawInvalidDisplay() {
        requireMainThread();
        if (generation == 0) return;
        state(DisplayPolicy.Admission.FAULTED);
        close();
    }

    private void state(DisplayPolicy.Admission value) {
        try { listener.state(value); }
        catch (RuntimeException failure) { error("state-listener", failure.getClass().getName()); }
    }

    private void error(String operation, String exceptionType) {
        try { listener.error(operation, exceptionType); }
        catch (RuntimeException ignored) { /* Cleanup cannot depend on diagnostics. */ }
    }

    private static void requireMainThread() {
        if (Looper.myLooper() != Looper.getMainLooper())
            throw new IllegalStateException("display window host must be used on the UI thread");
    }
}
