package org.claritylink.android;

import android.app.Activity;
import android.content.Intent;
import android.test.InstrumentationTestCase;
import android.view.Surface;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

/** Exercises only host-supplied TextureView Surface ownership on API 17. */
public final class TextureViewVideoOutputLifecycleTest extends InstrumentationTestCase {
    public void testSurfaceLifecycleAndGenerationWithdrawal() throws Throwable {
        final Activity activity = getInstrumentation().startActivitySync(
                new Intent(getInstrumentation().getTargetContext(),
                        TextureViewHostTestActivity.class)
                        .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
        final CountDownLatch[] available = new CountDownLatch[] {
                new CountDownLatch(1), new CountDownLatch(1), new CountDownLatch(1) };
        final CountDownLatch[] lost = new CountDownLatch[] {
                new CountDownLatch(1), new CountDownLatch(1), new CountDownLatch(1) };
        final Surface[] surfaces = new Surface[3];
        final String[] fault = new String[1];
        final TextureViewVideoOutput[] output = new TextureViewVideoOutput[1];
        final FrameLayout[] root = new FrameLayout[1];

        runTestOnUiThread(new Runnable() {
            public void run() {
                output[0] = new TextureViewVideoOutput(activity,
                        new TextureViewVideoOutput.Listener() {
                    public void onSurfaceChanged(long generation, Surface surface,
                                                 int width, int height) {
                        int index = (int) generation - 1;
                        if (index < 0 || index >= surfaces.length) return;
                        if (surface == null) {
                            lost[index].countDown();
                        } else {
                            surfaces[index] = surface;
                            available[index].countDown();
                        }
                    }
                    public void onOutputFault(long generation, String reason) {
                        fault[0] = generation + ":" + reason;
                    }
                });
                root[0] = new FrameLayout(activity);
                activity.setContentView(root[0]);
                root[0].addView(output[0], new FrameLayout.LayoutParams(
                        ViewGroup.LayoutParams.MATCH_PARENT,
                        ViewGroup.LayoutParams.MATCH_PARENT));
                assertTrue(output[0].activate(1));
            }
        });

        assertTrue("first TextureView Surface unavailable",
                available[0].await(10, TimeUnit.SECONDS));
        assertNotNull(surfaces[0]);
        assertTrue(surfaces[0].isValid());

        runTestOnUiThread(new Runnable() { public void run() {
            output[0].withdraw(1);
            assertFalse("old generation must not be reactivated", output[0].activate(1));
            assertTrue("new generation accepted", output[0].activate(2));
        }});
        assertTrue("first Surface withdrawal callback missing",
                lost[0].await(10, TimeUnit.SECONDS));
        assertTrue("second generation Surface unavailable",
                available[1].await(10, TimeUnit.SECONDS));
        assertNotNull(surfaces[1]);
        assertTrue(surfaces[1].isValid());
        assertNull("unexpected TextureView fault", fault[0]);

        runTestOnUiThread(new Runnable() { public void run() {
            root[0].removeView(output[0]);
        }});
        assertTrue("host removal must withdraw the Surface",
                lost[1].await(10, TimeUnit.SECONDS));
        assertFalse("Surface wrapper survived host removal", surfaces[1].isValid());
        runTestOnUiThread(new Runnable() { public void run() {
            root[0].addView(output[0], new FrameLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.MATCH_PARENT));
        }});
        assertFalse("detached output must not silently reactivate",
                available[2].await(1, TimeUnit.SECONDS));
        runTestOnUiThread(new Runnable() { public void run() {
            assertTrue("host must provide a fresh generation after reattachment",
                    output[0].activate(3));
        }});
        assertTrue("fresh generation Surface unavailable",
                available[2].await(10, TimeUnit.SECONDS));

        runTestOnUiThread(new Runnable() { public void run() {
            output[0].withdraw(1); // stale withdrawal cannot revoke generation 3
            assertTrue(surfaces[2].isValid());
            output[0].withdraw(3);
            output[0].close();
            output[0].close();
            activity.finish();
        }});
        assertTrue("third Surface withdrawal callback missing",
                lost[2].await(10, TimeUnit.SECONDS));
        assertFalse("released Surface wrapper remains valid", surfaces[2].isValid());
        assertNull("unexpected TextureView fault", fault[0]);
    }
}
