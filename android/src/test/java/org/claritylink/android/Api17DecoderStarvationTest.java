package org.claritylink.android;

import android.media.MediaCodecInfo;
import android.view.Surface;

import org.claritylink.renderer.DecodedFrame;

import java.nio.ByteBuffer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * Reproduces API17 MediaCodec OMX input-vs-output buffer starvation and verifies
 * that draining ready outputs in awaitInput() unblocks forward progress within bounded time.
 */
public final class Api17DecoderStarvationTest {
    private static void require(boolean condition, String message) {
        if (!condition) throw new AssertionError(message);
    }

    private static final class QueuedFrame {
        final long ptsUs;
        final boolean eos;
        QueuedFrame(long ptsUs, boolean eos) {
            this.ptsUs = ptsUs;
            this.eos = eos;
        }
    }

    /**
     * Simulated OMX MediaCodec with bounded pools: once readyOutputs reaches maxOutputSlots,
     * dequeueInputBuffer() returns INFO_TRY_AGAIN until releaseOutputBuffer() frees a slot.
     */
    private static final class StarvingFakeCodecBackend implements Api17SurfaceH264Decoder.CodecBackend {
        final ByteBuffer[] inputBuffers;
        final ByteBuffer[] outputBuffers;
        final boolean[] inputInUse;
        final boolean[] outputInUse;
        final ArrayDeque<QueuedFrame> readyOutputs = new ArrayDeque<QueuedFrame>();
        final ArrayDeque<QueuedFrame> pendingDecode = new ArrayDeque<QueuedFrame>();
        final int delayFramesBeforeEmit;
        final int w;
        final int h;
        int queuedFrames;
        boolean formatSent;
        boolean released;
        boolean permanentStarve;
        boolean holdOutputsInPending;
        int unreleasedOutputs;

        StarvingFakeCodecBackend(int inputSlots, int outputSlots, int delayFramesBeforeEmit,
                                 int width, int height) {
            this.inputBuffers = new ByteBuffer[inputSlots];
            this.inputInUse = new boolean[inputSlots];
            for (int i = 0; i < inputSlots; i++) inputBuffers[i] = ByteBuffer.allocate(4096);

            int yuvBytes = width * height * 3 / 2;
            this.outputBuffers = new ByteBuffer[outputSlots];
            this.outputInUse = new boolean[outputSlots];
            for (int i = 0; i < outputSlots; i++) {
                byte[] buf = new byte[yuvBytes];
                Arrays.fill(buf, 0, width * height, (byte) 80);
                Arrays.fill(buf, width * height, yuvBytes, (byte) 128);
                outputBuffers[i] = ByteBuffer.wrap(buf);
            }
            this.delayFramesBeforeEmit = delayFramesBeforeEmit;
            this.w = width;
            this.h = height;
        }

        public ByteBuffer[] getInputBuffers() { return inputBuffers; }
        public ByteBuffer[] getOutputBuffers() { return outputBuffers; }

        public int dequeueInputBuffer(long timeoutUs) {
            if (permanentStarve) return INFO_TRY_AGAIN;
            // OMX starvation condition: output pool is completely full of un-drained frames.
            if (readyOutputs.size() >= outputBuffers.length) {
                return INFO_TRY_AGAIN;
            }
            for (int i = 0; i < inputBuffers.length; i++) {
                if (!inputInUse[i]) {
                    inputInUse[i] = true;
                    return i;
                }
            }
            return INFO_TRY_AGAIN;
        }

        public void queueInputBuffer(int index, int offset, int size, long presentationTimeUs, int flags) {
            require(index >= 0 && index < inputBuffers.length && inputInUse[index], "valid dequeued input");
            inputInUse[index] = false;
            if ((flags & FLAG_CONFIG) != 0) return;
            boolean isEos = (flags & FLAG_EOS) != 0;
            if (isEos) {
                while (!pendingDecode.isEmpty()) readyOutputs.addLast(pendingDecode.removeFirst());
                readyOutputs.addLast(new QueuedFrame(presentationTimeUs, true));
                return;
            }
            queuedFrames++;
            pendingDecode.addLast(new QueuedFrame(presentationTimeUs, false));
            // Defer releasing outputs when explicitly parked to simulate full output-pool starvation.
            if (!holdOutputsInPending && queuedFrames > delayFramesBeforeEmit) {
                while (!pendingDecode.isEmpty() && readyOutputs.size() < outputBuffers.length) {
                    readyOutputs.addLast(pendingDecode.removeFirst());
                }
            }
        }

        public int dequeueOutputBuffer(Api17SurfaceH264Decoder.OutputMeta meta, long timeoutUs) {
            // A stream of status changes must not defeat the input deadline.
            if (permanentStarve) return INFO_BUFFERS_CHANGED;
            if (readyOutputs.isEmpty()) return INFO_TRY_AGAIN;
            if (!formatSent) {
                formatSent = true;
                return INFO_FORMAT_CHANGED;
            }
            for (int i = 0; i < outputBuffers.length; i++) {
                if (!outputInUse[i]) {
                    QueuedFrame next = readyOutputs.removeFirst();
                    outputInUse[i] = true;
                    unreleasedOutputs++;
                    meta.offset = 0;
                    meta.size = next.eos ? 0 : outputBuffers[i].capacity();
                    meta.presentationTimeUs = next.ptsUs;
                    meta.flags = next.eos ? FLAG_EOS : 0;
                    return i;
                }
            }
            return INFO_TRY_AGAIN;
        }

        public void releaseOutputBuffer(int index, boolean render) {
            require(index >= 0 && index < outputBuffers.length && outputInUse[index], "valid dequeued output");
            outputInUse[index] = false;
            unreleasedOutputs--;
        }

        public void readOutputFormat(Api17SurfaceH264Decoder.FormatMeta meta) {
            meta.reset();
            meta.hasWidth = true; meta.width = w;
            meta.hasHeight = true; meta.height = h;
            meta.hasColorFormat = true;
            meta.colorFormat = MediaCodecInfo.CodecCapabilities.COLOR_FormatYUV420Planar;
            meta.hasStride = true; meta.stride = w;
            meta.hasSliceHeight = true; meta.sliceHeight = h;
        }

        public void stopAndRelease() { released = true; }
    }

    private static final class FakeFactory implements Api17SurfaceH264Decoder.CodecFactory {
        final List<StarvingFakeCodecBackend> created = new ArrayList<StarvingFakeCodecBackend>();
        final int delayFrames;
        boolean permanentStarve;

        FakeFactory(int delayFrames) { this.delayFrames = delayFrames; }
        public boolean isSurfaceValid(Surface surface) { return true; }

        public Api17SurfaceH264Decoder.CodecBackend createSurfaceDecoder(int width, int height, Surface s) {
            StarvingFakeCodecBackend b = new StarvingFakeCodecBackend(2, 2, delayFrames, width, height);
            b.permanentStarve = permanentStarve;
            created.add(b);
            return b;
        }

        public Api17SurfaceH264Decoder.CodecBackend createBufferDecoder(int width, int height) {
            StarvingFakeCodecBackend b = new StarvingFakeCodecBackend(2, 2, delayFrames, width, height);
            b.permanentStarve = permanentStarve;
            created.add(b);
            return b;
        }

        public void logInfo(String tag, String message) { }
        public void logError(String tag, String message) { }
    }

    private static final byte[] TEST_CONFIG = new byte[] {
            0, 0, 0, 1, 103, 66, 0, 10,
            0, 0, 0, 1, 104, -50, 60, -128
    };
    private static final byte[] TEST_IDR = new byte[] { 0, 0, 0, 1, 101, 1, 2, 3 };
    private static final byte[] TEST_P = new byte[] { 0, 0, 0, 1, 65, 1, 2, 3 };

    public static void main(String[] args) {
        testSurfaceDecoderUnblocksStarvationAndDrainsEos();
        testBufferDecoderUnblocksStarvationPreservesFifoAndOwnership();
        testBoundedTimeoutOnTrueStarvation();
        System.out.println("API17_DECODER_STARVATION_PASS surface=unblocked buffer=fifo_owned timeout=bounded");
    }

    private static void testSurfaceDecoderUnblocksStarvationAndDrainsEos() {
        FakeFactory factory = new FakeFactory(1);
        Api17SurfaceH264Decoder decoder = new Api17SurfaceH264Decoder(16, 16, null, 1L, TEST_CONFIG, factory);
        StarvingFakeCodecBackend backend = factory.created.get(0);

        // Hold delayed outputs until two already-queued frames fill both output slots.
        backend.holdOutputsInPending = true;
        int r1 = decoder.decode(TEST_IDR, 10000L, 1L, 5L);
        int r2 = decoder.decode(TEST_P, 20000L, 1L, 5L);
        require(r1 == 0 && r2 == 0, "delayed initial frames fill backlog without immediate output");

        // Move both queued frames (10000L, 20000L) into readyOutputs so output pool is full and input starves!
        backend.holdOutputsInPending = false;
        while (!backend.pendingDecode.isEmpty() && backend.readyOutputs.size() < backend.outputBuffers.length) {
            backend.readyOutputs.addLast(backend.pendingDecode.removeFirst());
        }
        require(backend.dequeueInputBuffer(0L) == Api17SurfaceH264Decoder.CodecBackend.INFO_TRY_AGAIN,
                "precondition: input slots are starved while output pool is full");

        // Next decode(30000L) must drain ready outputs inside awaitInput() instead of throwing decoder_input_timeout.
        int r3 = decoder.decode(TEST_P, 30000L, 1L, 15L);
        require(r3 >= 2, "awaitInput drained starving outputs so input slot freed; rendered=" + r3);
        require(backend.unreleasedOutputs == 0, "no Surface output buffer leaked");

        // Queue one more frame delayed, then fill output pool right before signalEndOfStream().
        backend.holdOutputsInPending = true;
        decoder.decode(TEST_P, 40000L, 1L, 5L);
        backend.holdOutputsInPending = false;
        while (!backend.pendingDecode.isEmpty() && backend.readyOutputs.size() < backend.outputBuffers.length) {
            backend.readyOutputs.addLast(backend.pendingDecode.removeFirst());
        }
        int eosRendered = decoder.signalEndOfStream(50000L, 1L, 15L);
        require(eosRendered >= 1, "EOS drained pending frames and completed cleanly");
        require(backend.unreleasedOutputs == 0, "no output buffer leaked across EOS");

        decoder.close();
        decoder.close();
        require(backend.released, "close releases codec cleanly");
    }

    private static void testBufferDecoderUnblocksStarvationPreservesFifoAndOwnership() {
        FakeFactory factory = new FakeFactory(1);
        Api17BufferH264Decoder decoder = new Api17BufferH264Decoder(16, 16, 2L, TEST_CONFIG, factory);
        StarvingFakeCodecBackend backend = factory.created.get(0);

        backend.holdOutputsInPending = true;
        require(decoder.decode(TEST_IDR, 10000L, 2L, 5L) == null, "delayed frame 1");
        require(decoder.decode(TEST_P, 20000L, 2L, 5L) == null, "delayed frame 2");
        backend.holdOutputsInPending = false;
        while (!backend.pendingDecode.isEmpty() && backend.readyOutputs.size() < backend.outputBuffers.length) {
            backend.readyOutputs.addLast(backend.pendingDecode.removeFirst());
        }
        require(backend.dequeueInputBuffer(0L) == Api17SurfaceH264Decoder.CodecBackend.INFO_TRY_AGAIN,
                "precondition: buffer codec input starved while output pool is full");

        // Call 3 (30000L) drains 10000L and 20000L inside awaitInput(), queues 30000L, and returns 10000L in FIFO order.
        DecodedFrame f1 = decoder.decode(TEST_P, 30000L, 2L, 15L);
        require(f1 != null && f1.presentationTimeNs == 10000L * 1000L,
                "awaitInput unblocked input starvation and returned earliest FIFO frame");
        require(backend.unreleasedOutputs == 0, "every drained output buffer was released");
        require(decoder.pendingFrameCount() >= 1, "extra drained frames remain bounded in pending FIFO");

        // Call 4 (40000L) returns 20000L cleanly without dropping frames.
        DecodedFrame f2 = decoder.decode(TEST_P, 40000L, 2L, 15L);
        require(f2 != null && f2.presentationTimeNs == 20000L * 1000L, "FIFO order maintained across calls");

        decoder.reset(16, 16, 3L, TEST_CONFIG);
        require(backend.released, "reset releases prior codec");
        require(decoder.pendingFrameCount() == 0, "reset clears pending output queue");
        decoder.close();
    }

    private static void testBoundedTimeoutOnTrueStarvation() {
        FakeFactory factory = new FakeFactory(0);
        factory.permanentStarve = true;
        Api17SurfaceH264Decoder decoder = new Api17SurfaceH264Decoder(16, 16, null, 1L, TEST_CONFIG, factory);
        long startNs = System.nanoTime();
        boolean timedOut = false;
        try {
            decoder.decode(TEST_IDR, 10000L, 1L, 10L);
        } catch (Api17SurfaceH264Decoder.DecodeException expected) {
            timedOut = "decoder_input_timeout".equals(expected.getMessage());
        }
        long elapsedMs = (System.nanoTime() - startNs) / 1000000L;
        require(timedOut, "permanent input unavailability still raises decoder_input_timeout");
        require(elapsedMs < 100L, "timeout stays tightly bounded; elapsedMs=" + elapsedMs);
        decoder.close();
    }
}
