package org.claritylink.android;

import android.content.Context;
import android.hardware.display.DisplayManager;
import android.test.InstrumentationTestCase;
import android.view.Display;
import android.view.Surface;
import android.view.WindowManager;
import java.util.ArrayList;
import java.util.List;

/** Focused contract coverage for the independent WindowManager display host. */
public final class IndependentDisplayWindowHostTest extends InstrumentationTestCase {
    public void testSurfaceForwardingIsRevalidatedAfterStateCallback() {
        assertTrue(IndependentDisplayWindowHost.shouldForwardOutputSurface(
                7, 7, 7, false, false));
        // A synchronous state callback may close the host before the Surface is forwarded.
        assertFalse(IndependentDisplayWindowHost.shouldForwardOutputSurface(
                7, 7, 0, false, false));
        assertFalse(IndependentDisplayWindowHost.shouldForwardOutputSurface(
                7, 7, 8, false, false));
        // Closing still forwards the null callback needed to release the old consumer.
        assertTrue(IndependentDisplayWindowHost.shouldForwardOutputSurface(
                7, 7, 0, true, true));
        assertFalse(IndependentDisplayWindowHost.shouldForwardOutputSurface(
                6, 7, 0, true, true));
    }

    public void testOutputFaultOnlyForwardsForCurrentOpenGeneration() {
        assertTrue(IndependentDisplayWindowHost.shouldForwardOutputFault(7, 7, 7, false));
        assertFalse(IndependentDisplayWindowHost.shouldForwardOutputFault(6, 7, 7, false));
        assertFalse(IndependentDisplayWindowHost.shouldForwardOutputFault(7, 7, 0, false));
        assertFalse(IndependentDisplayWindowHost.shouldForwardOutputFault(7, 7, 7, true));
    }

    public void testHondaAdmissionFailsClosedBeforeWindowManagerAccess() throws Throwable {
        final Context context = getInstrumentation().getTargetContext();
        final DisplayManager manager = (DisplayManager) context.getSystemService(Context.DISPLAY_SERVICE);
        final Display display = manager.getDisplay(Display.DEFAULT_DISPLAY);
        final List<DisplayPolicy.Admission> observed = new ArrayList<DisplayPolicy.Admission>();
        final int[] surfaceCallbacks = new int[1];
        final boolean[] admitted = new boolean[1];
        final IndependentDisplayWindowHost host = new IndependentDisplayWindowHost(
                new IndependentDisplayWindowHost.Listener() {
                    public void state(DisplayPolicy.Admission state) { observed.add(state); }
                    public void error(String operation, String exceptionType) {
                        fail("unexpected error before the fail-closed policy gate: " + operation);
                    }
                });
        runTestOnUiThread(new Runnable() { public void run() {
            admitted[0] = host.show(context, display, 7,
                    DisplayPolicy.WarningVisibilityPolicy.unknown(),
                    new DisplayPolicy.Layout(800, 480, 0, 0, 800, 480, 0, false),
                    new TextureViewVideoOutput.Listener() {
                        public void onSurfaceChanged(long generation, Surface surface,
                                                     int width, int height) { surfaceCallbacks[0]++; }
                        public void onOutputFault(long generation, String reason) { }
                    });
            host.close();
            host.close();
        }});
        assertFalse("unknown warning visibility cannot admit a production window", admitted[0]);
        assertTrue(observed.contains(DisplayPolicy.Admission.BLOCKED_HONDA_SAFETY));
        assertEquals("no media Surface is published while admission is blocked", 0, surfaceCallbacks[0]);
    }

    public void testWindowParamsUseDisplayBoundsAndNonFocusableAlertBelowWarningOverlay() {
        DisplayPolicy.Layout layout = new DisplayPolicy.Layout(1024, 600, 12, 18, 640, 360, 90, false);
        WindowManager.LayoutParams params = IndependentDisplayWindowHost.layoutParams(layout);
        assertEquals(640, params.width);
        assertEquals(360, params.height);
        assertEquals(12, params.x);
        assertEquals(18, params.y);
        assertEquals(android.view.Gravity.TOP | android.view.Gravity.LEFT, params.gravity);
        assertEquals(WindowManager.LayoutParams.TYPE_SYSTEM_ALERT, params.type);
        assertTrue(IndependentDisplayWindowHost.isAllowedLabWindowType(params.type));
        assertFalse(IndependentDisplayWindowHost.isAllowedLabWindowType(
                WindowManager.LayoutParams.TYPE_SYSTEM_OVERLAY));
        assertTrue((params.flags & WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE) != 0);
        assertTrue((params.flags & WindowManager.LayoutParams.FLAG_HARDWARE_ACCELERATED) != 0);
    }
}
