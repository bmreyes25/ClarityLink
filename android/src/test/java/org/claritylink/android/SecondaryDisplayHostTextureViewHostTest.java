package org.claritylink.android;

import android.app.Activity;
import android.content.Intent;
import android.hardware.display.DisplayManager;
import android.test.InstrumentationTestCase;
import android.view.Display;
import android.view.Surface;
import android.view.ViewGroup;
import android.view.TextureView;
import android.widget.FrameLayout;
import android.util.Base64;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

/** Verifies the Presentation host selects one Surface owner for custom content. */
public final class SecondaryDisplayHostTextureViewHostTest extends InstrumentationTestCase {
    public void testHostSuppliedTextureViewDoesNotGetFallbackSurfaceView() {
        assertFalse(SecondaryDisplayHost.needsFallbackSurface(new HostedListener()));
    }

    public void testDefaultPresentationRetainsFallbackSurfaceView() {
        assertTrue(SecondaryDisplayHost.needsFallbackSurface(new DefaultListener()));
    }

    public void testPresentationHostCanUseTextureViewSurfaceEndToEndInLab() throws Throwable {
        final Activity activity = getInstrumentation().startActivitySync(
                new Intent(getInstrumentation().getTargetContext(), TextureViewHostTestActivity.class)
                        .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
        final CountDownLatch available = new CountDownLatch(1);
        final CountDownLatch withdrawn = new CountDownLatch(1);
        final Surface[] received = new Surface[1];
        final FrameLayout[] hostedRoot = new FrameLayout[1];
        final HostedTextureListener hosted = new HostedTextureListener(available, withdrawn, received);
        final SecondaryDisplayHost[] host = new SecondaryDisplayHost[1];
        final long generation = 41;
        host[0] = new SecondaryDisplayHost(hosted);
        hosted.host = host[0];
        hosted.generation = generation;

        try {
        runTestOnUiThread(new Runnable() { public void run() {
            DisplayManager manager = (DisplayManager) activity.getSystemService(
                    Activity.DISPLAY_SERVICE);
            Display display = manager.getDisplay(Display.DEFAULT_DISPLAY);
            assertNotNull("API 17 emulator default display", display);
            assertTrue("isolated lab Presentation admitted",
                    host[0].showOfflineLabForRuntimeTest(activity, display, generation,
                            DisplayPolicy.FULL_FRAME_TEST_LAYOUT));
            hostedRoot[0] = hosted.root;
        }});

        assertTrue("Presentation-hosted TextureView Surface unavailable",
                available.await(10, TimeUnit.SECONDS));
        assertNotNull(received[0]);
        assertTrue(received[0].isValid());
        assertTrue("host callback accepted the active TextureView Surface", hosted.surfaceAccepted);
        assertNull("unexpected TextureView fault", hosted.fault);
        assertNotNull(hostedRoot[0]);
        assertEquals("only the explicitly supplied TextureView is in the Presentation root",
                1, hostedRoot[0].getChildCount());
        assertTrue(hostedRoot[0].getChildAt(0) instanceof TextureView);

        byte[] fixture = readFixture(activity);
        byte[] codecConfig = Api17SurfaceH264Decoder.extractCodecConfig(fixture);
        byte[][] frames = Api17SurfaceH264Decoder.extractVclFrames(fixture);
        assertTrue("synthetic H.264 fixture has two VCL access units", frames.length >= 2);
        hosted.decoder = new Api17SurfaceH264Decoder(32, 32, received[0], generation, codecConfig);
        int rendered = hosted.decoder.decode(frames[0], 100000L, generation, 3000L);
        rendered += hosted.decoder.decode(frames[1], 200000L, generation, 3000L);
        assertTrue("MediaCodec submitted a decoded frame to the Presentation TextureView Surface",
                rendered > 0);
        hosted.decoder.signalEndOfStream(300000L, generation, 3000L);
        assertTrue(hosted.decoder.getOutputFrameCount() > 0);

        final boolean[] staleAccepted = new boolean[1];
        runTestOnUiThread(new Runnable() { public void run() {
            staleAccepted[0] = host[0].hostedSurfaceChanged(generation - 1, received[0]);
        }});
        assertFalse("stale generation Surface rejected", staleAccepted[0]);

        runTestOnUiThread(new Runnable() { public void run() {
            host[0].close();
            activity.finish();
        }});
        assertTrue("Presentation teardown did not withdraw TextureView Surface",
                withdrawn.await(10, TimeUnit.SECONDS));
        assertTrue("host callback accepted Surface withdrawal", hosted.withdrawalAccepted);
        assertTrue("decoder was released synchronously when host withdrew the Surface",
                hosted.decoderClosedOnWithdrawal);
        assertFalse("released Surface wrapper remains valid", received[0].isValid());
        } finally {
            runTestOnUiThread(new Runnable() { public void run() {
                host[0].close();
                activity.finish();
            }});
        }
    }

    private byte[] readFixture(Activity activity) throws Exception {
        InputStream input = activity.getAssets().open("type111-blue-32x32.h264.b64");
        ByteArrayOutputStream output = new ByteArrayOutputStream();
        byte[] buffer = new byte[1024];
        int count;
        while ((count = input.read(buffer)) != -1) {
            if (output.size() + count > 16384) throw new IllegalStateException("fixture too large");
            output.write(buffer, 0, count);
        }
        input.close();
        return Base64.decode(output.toByteArray(), Base64.DEFAULT);
    }

    private static class DefaultListener implements SecondaryDisplayHost.Listener {
        public void state(DisplayPolicy.Admission state) { }
        public void surface(Surface surface) { }
        public void error(String operation, String exceptionType) { }
    }

    private static final class HostedListener extends DefaultListener
            implements SecondaryDisplayHost.HostedContentListener {
        public void presentationRoot(FrameLayout root) { }
    }

    private final class HostedTextureListener extends DefaultListener
            implements SecondaryDisplayHost.HostedContentListener,
                       TextureViewVideoOutput.Listener {
        private final CountDownLatch available;
        private final CountDownLatch withdrawn;
        private final Surface[] received;
        SecondaryDisplayHost host;
        long generation;
        FrameLayout root;
        TextureViewVideoOutput output;
        boolean surfaceAccepted;
        boolean withdrawalAccepted;
        boolean decoderClosedOnWithdrawal;
        String fault;
        volatile Api17SurfaceH264Decoder decoder;
        HostedTextureListener(CountDownLatch available, CountDownLatch withdrawn,
                              Surface[] received) {
            this.available = available;
            this.withdrawn = withdrawn;
            this.received = received;
        }
        public void presentationRoot(FrameLayout presentationRoot) {
            root = presentationRoot;
            output = new TextureViewVideoOutput(presentationRoot.getContext(), this);
            root.addView(output, new FrameLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.MATCH_PARENT));
            assertTrue(output.activate(generation));
        }
        public void onSurfaceChanged(long eventGeneration, Surface surface,
                                     int width, int height) {
            boolean accepted = host.hostedSurfaceChanged(eventGeneration, surface);
            if (surface == null) {
                withdrawalAccepted |= accepted;
                if (accepted) withdrawn.countDown();
            } else {
                surfaceAccepted |= accepted;
                if (accepted) {
                    received[0] = surface;
                    available.countDown();
                }
            }
        }
        public void onOutputFault(long eventGeneration, String reason) {
            fault = eventGeneration + ":" + reason;
        }
        @Override public void surface(Surface surface) {
            if (surface == null && decoder != null) {
                decoder.close();
                decoder = null;
                decoderClosedOnWithdrawal = true;
            }
        }
    }
}
