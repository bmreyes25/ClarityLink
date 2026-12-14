package org.claritylink.android;

import android.content.Context;
import android.hardware.display.DisplayManager;
import android.view.Display;
import android.view.Surface;
import android.view.WindowManager;

import java.util.ArrayList;
import java.util.List;

/**
 * Verifies synthetic warning withdrawal in IndependentDisplayWindowHost:
 * 1) Never request TYPE_SYSTEM_OVERLAY (2006) in the lab.
 * 2) Reject admission when warning precedence is unverified or unknown (fail closed).
 * 3) Immediately withdraw active presentation when factory warning becomes active or precedence drops.
 */
public final class IndependentDisplayWindowPrecedenceTest {
    private static void require(boolean condition, String message) {
        if (!condition) throw new AssertionError(message);
    }

    private static final class RecordingOps implements IndependentDisplayWindowHost.HostOps {
        int addCount;
        int removeCount;
        int lastWindowType = -1;
        boolean displayWatched;
        boolean sessionActivated;
        boolean sessionClosed;
        TextureViewVideoOutput.Listener activeVideoListener;
        long activeGeneration;

        public boolean isMainThread() { return true; }
        public boolean hasOverlayPermission(Context context) { return true; }

        public boolean beginDisplayWatch(Context context, Display display,
                                         DisplayManager.DisplayListener listener) {
            displayWatched = true;
            return true;
        }

        public void endDisplayWatch() { displayWatched = false; }
        public Context createWindowContext(Context context, Display display) { return context; }

        public IndependentDisplayWindowHost.SurfaceSession createSurfaceSession(
                Context windowContext, DisplayPolicy.Layout layout, long generation,
                TextureViewVideoOutput.Listener listener) {
            activeVideoListener = listener;
            activeGeneration = generation;
            sessionClosed = false;
            return new IndependentDisplayWindowHost.SurfaceSession() {
                public boolean activate(long gen) {
                    sessionActivated = true;
                    return true;
                }
                public void close() {
                    sessionClosed = true;
                    sessionActivated = false;
                    if (activeVideoListener != null) {
                        activeVideoListener.onSurfaceChanged(activeGeneration, null, 0, 0);
                    }
                }
            };
        }

        public void addWindow(IndependentDisplayWindowHost.SurfaceSession session,
                              DisplayPolicy.Layout layout, int windowType) {
            addCount++;
            lastWindowType = windowType;
        }

        public void removeWindow(IndependentDisplayWindowHost.SurfaceSession session) {
            removeCount++;
        }
    }

    public static void main(String[] args) {
        DisplayPolicy.Layout validLayout = new DisplayPolicy.Layout(800, 480, 0, 0, 800, 480, 0, false);
        // Verify default selected window type constant and precedence predicates without allocating Android Stub! objects.
        require(IndependentDisplayWindowHost.DEFAULT_WINDOW_TYPE == 2003,
                "default host window type uses TYPE_SYSTEM_ALERT (2003)");
        require(IndependentDisplayWindowHost.DEFAULT_WINDOW_TYPE == WindowManager.LayoutParams.TYPE_SYSTEM_ALERT,
                "matches Android TYPE_SYSTEM_ALERT constant");
        require(IndependentDisplayWindowHost.isAllowedLabWindowType(
                        IndependentDisplayWindowHost.DEFAULT_WINDOW_TYPE),
                "only the selected lab type is allowed");
        require(!IndependentDisplayWindowHost.isAllowedLabWindowType(
                WindowManager.LayoutParams.TYPE_SYSTEM_OVERLAY),
                "TYPE_SYSTEM_OVERLAY (2006) must be rejected to preserve factory warning priority");
        require(!IndependentDisplayWindowHost.isAllowedLabWindowType(
                WindowManager.LayoutParams.TYPE_PRIORITY_PHONE),
                "TYPE_PRIORITY_PHONE (2007) must be rejected");

        require(!IndependentDisplayWindowHost.isAllowedLabWindowType(
                WindowManager.LayoutParams.TYPE_APPLICATION),
                "smaller numeric types do not imply warning precedence");

        final List<DisplayPolicy.Admission> states = new ArrayList<DisplayPolicy.Admission>();
        final int[] surfaceNullCallbacks = new int[1];
        RecordingOps ops = new RecordingOps();
        IndependentDisplayWindowHost host = new IndependentDisplayWindowHost(
                new IndependentDisplayWindowHost.Listener() {
                    public void state(DisplayPolicy.Admission state) { states.add(state); }
                    public void error(String operation, String exceptionType) {
                        throw new AssertionError("unexpected error: " + operation + ":" + exceptionType);
                    }
                }, ops);

        TextureViewVideoOutput.Listener videoListener = new TextureViewVideoOutput.Listener() {
            public void onSurfaceChanged(long generation, Surface surface, int width, int height) {
                if (surface == null) surfaceNullCallbacks[0]++;
            }
            public void onOutputFault(long generation, String reason) { }
        };

        // 1. Production show() ALWAYS fails closed even with APPROVED label because safeForHonda() == false.
        DisplayPolicy.WarningVisibilityPolicy approvedLabelOnly =
                new DisplayPolicy.WarningVisibilityPolicy(
                        DisplayPolicy.Evidence.APPROVED, true, true, true, true);
        require(!approvedLabelOnly.safeForHonda(), "safeForHonda() stays false");
        require(!host.show(null, null, 11L, approvedLabelOnly, validLayout, videoListener),
                "production show() must remain disabled while safeForHonda() is false");
        require(ops.addCount == 0, "blocked admission never calls WindowManager.addView");
        require(states.contains(DisplayPolicy.Admission.BLOCKED_HONDA_SAFETY),
                "blocked state emitted");

        // 2. Reject TYPE_SYSTEM_OVERLAY (2006) even when synthetic warning-withdrawal test is enabled.
        states.clear();
        require(!host.showForPrecedenceWithdrawalTest(12L, approvedLabelOnly, validLayout,
                WindowManager.LayoutParams.TYPE_SYSTEM_OVERLAY, videoListener),
                "overlay type 2006 rejected");
        require(ops.addCount == 0, "colliding overlay type rejected before addView");
        require(states.contains(DisplayPolicy.Admission.BLOCKED_HONDA_SAFETY), "collision blocked");

        // 3. Reject incomplete warning policy (warningsVisible=false or blankOnInterrupt=false).
        DisplayPolicy.WarningVisibilityPolicy missingInterruptBlank =
                new DisplayPolicy.WarningVisibilityPolicy(
                        DisplayPolicy.Evidence.APPROVED, true, false, true, false);
        require(!host.showForPrecedenceWithdrawalTest(13L, missingInterruptBlank, validLayout,
                WindowManager.LayoutParams.TYPE_SYSTEM_ALERT, videoListener),
                "unverified interrupt blanking rejected");
        require(ops.addCount == 0, "unverified warning policy blocked before addView");

        // 4. PlatformHostOps must refuse synthetic precedence test entry.
        boolean platformRejected = false;
        try {
            new IndependentDisplayWindowHost(new IndependentDisplayWindowHost.Listener() {
                public void state(DisplayPolicy.Admission state) { }
                public void error(String operation, String exceptionType) { }
            }).showForPrecedenceWithdrawalTest(14L, approvedLabelOnly, validLayout,
                    WindowManager.LayoutParams.TYPE_SYSTEM_ALERT, videoListener);
        } catch (IllegalStateException expected) {
            platformRejected = true;
        }
        require(platformRejected, "PlatformHostOps refuses synthetic test admission");

        // 5. Admit synthetic lower-layer test session, then trigger factory warning and verify withdrawal.
        states.clear();
        require(host.showForPrecedenceWithdrawalTest(15L, approvedLabelOnly, validLayout,
                WindowManager.LayoutParams.TYPE_SYSTEM_ALERT, videoListener),
                "synthetic alert layer session opens");
        require(host.isPresentationActive() && ops.addCount == 1 &&
                ops.lastWindowType == WindowManager.LayoutParams.TYPE_SYSTEM_ALERT,
                "synthetic session uses the selected lab type");

        host.setFactoryWarningActive(true);
        require(!host.isPresentationActive() && ops.sessionClosed && !ops.sessionActivated,
                "active factory warning withdraws presentation synchronously");
        require(ops.removeCount == 1 && surfaceNullCallbacks[0] == 1 && !ops.displayWatched,
                "surface withdrawn, display listener unregistered, window removed");
        require(states.contains(DisplayPolicy.Admission.WARNING_PREEMPTED_LAB) &&
                states.contains(DisplayPolicy.Admission.DISMISS_REQUESTED),
                "warning preemption and dismiss states recorded");

        // Cannot re-admit while factory warning stays active.
        require(!host.showForPrecedenceWithdrawalTest(16L, approvedLabelOnly, validLayout,
                WindowManager.LayoutParams.TYPE_SYSTEM_ALERT, videoListener),
                "re-admission blocked while warning active");
        require(ops.addCount == 1, "no new window added while warning active");

        // 6. Clear warning, reopen synthetic session, then lose precedence status -> immediate withdrawal.
        host.setFactoryWarningActive(false);
        require(host.showForPrecedenceWithdrawalTest(17L, approvedLabelOnly, validLayout,
                WindowManager.LayoutParams.TYPE_SYSTEM_ALERT, videoListener),
                "reopens after warning clears in synthetic test");
        states.clear();
        host.onWarningPrecedenceChanged(false);
        require(!host.isPresentationActive() && ops.removeCount == 2 &&
                surfaceNullCallbacks[0] == 2 &&
                states.contains(DisplayPolicy.Admission.BLOCKED_HONDA_SAFETY) &&
                states.contains(DisplayPolicy.Admission.DISMISS_REQUESTED),
                "lost warning precedence withdraws presentation immediately");

        System.out.println("WINDOW_WARNING_PRECEDENCE_PASS overlay_2006=REJECTED alert_2003=LAB_ONLY preemption=SYNCHRONOUS");
    }
}
