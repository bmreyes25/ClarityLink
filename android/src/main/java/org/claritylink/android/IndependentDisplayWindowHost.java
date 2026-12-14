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
    static final int DEFAULT_WINDOW_TYPE =
            WindowManager.LayoutParams.TYPE_SYSTEM_ALERT;

    public interface Listener {
        void state(DisplayPolicy.Admission state);
        void error(String operation, String exceptionType);
    }

    interface SurfaceSession {
        boolean activate(long generation);
        void close();
    }

    interface HostOps {
        boolean isMainThread();
        boolean hasOverlayPermission(Context context);
        boolean beginDisplayWatch(Context context, Display display,
                                  DisplayManager.DisplayListener displayListener);
        void endDisplayWatch();
        Context createWindowContext(Context context, Display display);
        SurfaceSession createSurfaceSession(Context windowContext, DisplayPolicy.Layout layout,
                                            long generation, TextureViewVideoOutput.Listener listener);
        void addWindow(SurfaceSession session, DisplayPolicy.Layout layout, int windowType);
        void removeWindow(SurfaceSession session);
    }

    private final Listener listener;
    private final HostOps ops;
    private SurfaceSession surfaceSession;
    private int targetDisplayId = -1;
    private long generation;
    private boolean closing;
    private boolean factoryWarningActive;

    public IndependentDisplayWindowHost(Listener listener) {
        this(listener, null);
    }

    IndependentDisplayWindowHost(Listener listener, HostOps ops) {
        if (listener == null) throw new IllegalArgumentException("listener required");
        this.listener = listener;
        this.ops = ops != null ? ops : new PlatformHostOps();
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
        return showWithWindowType(context, display, requestedGeneration, warningPolicy,
                layout, DEFAULT_WINDOW_TYPE, videoListener);
    }

    boolean showWithWindowType(Context context, Display display, long requestedGeneration,
                               DisplayPolicy.WarningVisibilityPolicy warningPolicy,
                               DisplayPolicy.Layout layout, int windowType,
                               TextureViewVideoOutput.Listener videoListener) {
        return showInternal(context, display, requestedGeneration, warningPolicy, layout,
                windowType, videoListener, false);
    }

    /** Host-unit-test-only entry point (rejected on PlatformHostOps) to exercise warning withdrawal. */
    boolean showForPrecedenceWithdrawalTest(long requestedGeneration,
                                            DisplayPolicy.WarningVisibilityPolicy warningPolicy,
                                            DisplayPolicy.Layout layout, int windowType,
                                            TextureViewVideoOutput.Listener videoListener) {
        if (ops instanceof PlatformHostOps) {
            throw new IllegalStateException("synthetic precedence test cannot run against PlatformHostOps");
        }
        return showInternal(null, null, requestedGeneration, warningPolicy, layout,
                windowType, videoListener, true);
    }

    private boolean showInternal(Context context, Display display, long requestedGeneration,
                                 DisplayPolicy.WarningVisibilityPolicy warningPolicy,
                                 DisplayPolicy.Layout layout, int windowType,
                                 TextureViewVideoOutput.Listener videoListener,
                                 boolean syntheticPrecedenceTest) {
        requireMainThread();
        close();
        if (requestedGeneration <= 0 || warningPolicy == null || layout == null ||
                layout.testOnly || videoListener == null) {
            state(DisplayPolicy.Admission.FAULTED);
            return false;
        }
        if (ops instanceof PlatformHostOps && (context == null || display == null || !display.isValid())) {
            state(DisplayPolicy.Admission.FAULTED);
            return false;
        }

        state(DisplayPolicy.Admission.DISPLAY_ENUMERATED);
        // Keep factory warning precedence ahead of every WindowManager operation.
        boolean precedenceOk = syntheticPrecedenceTest
                ? hasStructuralWarningPrecedence(warningPolicy, windowType, factoryWarningActive)
                : hasEstablishedWarningPrecedence(warningPolicy, windowType, factoryWarningActive);
        if (!precedenceOk) {
            state(DisplayPolicy.Admission.BLOCKED_HONDA_SAFETY);
            return false;
        }
        if (!ops.hasOverlayPermission(context)) {
            state(DisplayPolicy.Admission.WINDOW_REJECTED);
            error("overlay-permission", "SecurityException");
            return false;
        }

        try {
            if (!ops.beginDisplayWatch(context, display, this)) {
                throw new IllegalStateException("selected display is no longer available");
            }
            targetDisplayId = ops instanceof PlatformHostOps ? display.getDisplayId() : 1;
            generation = requestedGeneration;
            Context displayContext = ops.createWindowContext(context, display);
            state(DisplayPolicy.Admission.DISPLAY_CONTEXT_READY);

            surfaceSession = ops.createSurfaceSession(displayContext, layout, requestedGeneration,
                    new OutputListener(requestedGeneration, videoListener));
            state(DisplayPolicy.Admission.WINDOW_CONSTRUCTED);

            state(DisplayPolicy.Admission.WINDOW_ADMISSION_REQUESTED);
            ops.addWindow(surfaceSession, layout, windowType);
            if (!surfaceSession.activate(requestedGeneration)) {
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

    /** Withdraws active presentation immediately when a factory warning becomes active. */
    public void setFactoryWarningActive(boolean active) {
        requireMainThread();
        factoryWarningActive = active;
        if (active && generation > 0) {
            state(DisplayPolicy.Admission.WARNING_PREEMPTED_LAB);
            close();
        }
    }

    /** Withdraws active presentation immediately if warning-layer precedence becomes unverified. */
    public void onWarningPrecedenceChanged(boolean precedenceEstablished) {
        requireMainThread();
        if (!precedenceEstablished && generation > 0) {
            state(DisplayPolicy.Admission.BLOCKED_HONDA_SAFETY);
            close();
        }
    }

    public boolean isFactoryWarningActive() { return factoryWarningActive; }
    public boolean isPresentationActive() { return generation > 0 && surfaceSession != null; }

    /** Withdraws decoder use before removing the root window. Safe to repeat. */
    public void close() {
        requireMainThread();
        if (closing) return;
        closing = true;
        SurfaceSession oldSession = surfaceSession;
        surfaceSession = null;
        targetDisplayId = -1;
        generation = 0;

        try {
            ops.endDisplayWatch();
        } catch (RuntimeException failure) {
            error("display-listener-unregister", failure.getClass().getName());
        }
        try {
            if (oldSession != null) oldSession.close();
        } catch (RuntimeException failure) {
            error("texture-output-close", failure.getClass().getName());
        }
        try {
            if (oldSession != null) {
                state(DisplayPolicy.Admission.DISMISS_REQUESTED);
                ops.removeWindow(oldSession);
            }
        } catch (RuntimeException failure) {
            error("window-remove", failure.getClass().getName());
        } finally {
            closing = false;
        }
    }

    static boolean isAllowedLabWindowType(int windowType) {
        return windowType == DEFAULT_WINDOW_TYPE;
    }

    static boolean hasStructuralWarningPrecedence(
            DisplayPolicy.WarningVisibilityPolicy warningPolicy, int windowType,
            boolean factoryWarningActive) {
        return warningPolicy != null &&
                warningPolicy.evidence == DisplayPolicy.Evidence.APPROVED &&
                warningPolicy.warningsVisible &&
                warningPolicy.blankOnInterrupt &&
                !factoryWarningActive &&
                isAllowedLabWindowType(windowType);
    }

    static boolean hasEstablishedWarningPrecedence(
            DisplayPolicy.WarningVisibilityPolicy warningPolicy, int windowType,
            boolean factoryWarningActive) {
        return warningPolicy != null &&
                warningPolicy.safeForHonda() &&
                hasStructuralWarningPrecedence(warningPolicy, windowType, factoryWarningActive);
    }

    static WindowManager.LayoutParams layoutParams(DisplayPolicy.Layout layout) {
        WindowManager.LayoutParams params = new WindowManager.LayoutParams();
        params.width = layout.width;
        params.height = layout.height;
        params.x = layout.x;
        params.y = layout.y;
        params.gravity = Gravity.TOP | Gravity.LEFT;
        // A lab type allowlist cannot establish physical warning visibility.
        params.type = DEFAULT_WINDOW_TYPE;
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

    private final class PlatformSurfaceSession implements SurfaceSession {
        final FrameLayout root;
        final TextureViewVideoOutput output;
        final WindowManager windowManager;
        boolean added;

        PlatformSurfaceSession(Context displayContext, WindowManager windowManager,
                               DisplayPolicy.Layout layout, long requestedGeneration,
                               TextureViewVideoOutput.Listener listener) {
            this.windowManager = windowManager;
            this.root = new FrameLayout(displayContext);
            this.output = new TextureViewVideoOutput(displayContext, listener);
            this.output.setRotation(layout.rotation);
            this.root.addView(this.output, new FrameLayout.LayoutParams(
                    layout.width, layout.height, Gravity.TOP | Gravity.LEFT));
        }

        public boolean activate(long requestedGeneration) { return output.activate(requestedGeneration); }
        public void close() { output.close(); }
    }

    private final class PlatformHostOps implements HostOps {
        private Handler mainHandler;
        private DisplayManager displayManager;
        private DisplayManager.DisplayListener watchedListener;

        public boolean isMainThread() { return Looper.myLooper() == Looper.getMainLooper(); }

        public boolean hasOverlayPermission(Context context) {
            return context.checkCallingOrSelfPermission(Manifest.permission.SYSTEM_ALERT_WINDOW) ==
                    PackageManager.PERMISSION_GRANTED;
        }

        public boolean beginDisplayWatch(Context context, Display display,
                                         DisplayManager.DisplayListener listener) {
            displayManager = (DisplayManager) context.getSystemService(Context.DISPLAY_SERVICE);
            if (displayManager == null || displayManager.getDisplay(display.getDisplayId()) == null ||
                    !displayManager.getDisplay(display.getDisplayId()).isValid()) {
                return false;
            }
            if (mainHandler == null) mainHandler = new Handler(Looper.getMainLooper());
            watchedListener = listener;
            displayManager.registerDisplayListener(listener, mainHandler);
            return true;
        }

        public void endDisplayWatch() {
            DisplayManager manager = displayManager;
            DisplayManager.DisplayListener listener = watchedListener;
            displayManager = null;
            watchedListener = null;
            if (manager != null && listener != null) manager.unregisterDisplayListener(listener);
        }

        public Context createWindowContext(Context context, Display display) {
            return context.createDisplayContext(display);
        }

        public SurfaceSession createSurfaceSession(Context windowContext, DisplayPolicy.Layout layout,
                                                   long requestedGeneration,
                                                   TextureViewVideoOutput.Listener listener) {
            WindowManager wm = (WindowManager) windowContext.getSystemService(Context.WINDOW_SERVICE);
            if (wm == null) throw new IllegalStateException("WindowManager unavailable");
            return new PlatformSurfaceSession(windowContext, wm, layout, requestedGeneration, listener);
        }

        public void addWindow(SurfaceSession session, DisplayPolicy.Layout layout, int windowType) {
            if (!isAllowedLabWindowType(windowType)) {
                throw new IllegalArgumentException("window type cannot match or exceed factory warning overlay");
            }
            PlatformSurfaceSession platform = (PlatformSurfaceSession) session;
            WindowManager.LayoutParams params = layoutParams(layout);
            params.type = windowType;
            platform.windowManager.addView(platform.root, params);
            platform.added = true;
        }

        public void removeWindow(SurfaceSession session) {
            PlatformSurfaceSession platform = (PlatformSurfaceSession) session;
            if (platform.added) {
                platform.added = false;
                platform.windowManager.removeViewImmediate(platform.root);
            }
        }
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

    private void requireMainThread() {
        if (!ops.isMainThread())
            throw new IllegalStateException("display window host must be used on the UI thread");
    }
}
