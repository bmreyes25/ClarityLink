package org.claritylink.android;

import android.media.MediaCodec;
import android.media.MediaFormat;
import android.util.Log;
import android.view.Surface;
import java.io.ByteArrayOutputStream;
import java.util.Arrays;
import java.nio.ByteBuffer;

/**
 * API16+ MediaCodec H.264 adapter for already-authenticated, clear lab access units.
 * Surface is borrowed from its display owner and is never released by this class.
 */
public final class Api17SurfaceH264Decoder {
    public static final int MAX_ACCESS_UNIT_BYTES = 2 * 1024 * 1024;
    private static final long CODEC_POLL_US = 10000L;

    private final CodecFactory codecFactory;
    private CodecBackend codec;
    private ByteBuffer[] inputBuffers;
    private Surface surface;
    private long generation;
    private long streamGeneration;
    private int width;
    private int height;
    private byte[] codecConfig;
    private long lastQueuedPresentationTimeUs = -1;
    private long lastOutputPresentationTimeUs = -1;
    private boolean started;
    private boolean closed;
    private boolean configurationPending;
    private long inputAccessUnits;
    private long outputFrames;
    private final OutputMeta outputMeta = new OutputMeta();
    private final FormatMeta formatMeta = new FormatMeta();

    public Api17SurfaceH264Decoder(int width, int height, Surface surface, long generation,
                                   byte[] codecConfig) {
        this(width, height, surface, generation, codecConfig, DEFAULT_CODEC_FACTORY);
    }

    Api17SurfaceH264Decoder(int width, int height, Surface surface, long generation,
                            byte[] codecConfig, CodecFactory codecFactory) {
        if (codecFactory == null) throw new DecodeException("invalid_decoder_configuration");
        this.codecFactory = codecFactory;
        configure(width, height, surface, generation, codecConfig);
    }

    /**
     * Queues one Annex-B access unit and waits for at most its first decoded output.
     * Calls are synchronous, so at most one compressed access unit is in flight; callers
     * must provide one access unit per frame. Returns 1 when output is submitted to the
     * borrowed Surface, or 0 when a codec delays output. Submission does not confirm
     * physical scanout. Multi-picture access units are outside this adapter's contract.
     */
    public synchronized int decode(byte[] accessUnit, long presentationTimeUs,
                                    long frameGeneration, long timeoutMs) {
        ensureOpen();
        if (frameGeneration != generation || presentationTimeUs < 0 ||
                presentationTimeUs <= lastQueuedPresentationTimeUs) {
            throw new DecodeException("stale_frame_or_timestamp");
        }
        if (accessUnit == null || accessUnit.length == 0 || accessUnit.length > MAX_ACCESS_UNIT_BYTES ||
                !validAccessUnit(accessUnit)) {
            throw new DecodeException("invalid_h264_access_unit");
        }
        if (timeoutMs < 1 || timeoutMs > 5000) throw new DecodeException("invalid_decode_timeout");

        long deadline = System.nanoTime() + timeoutMs * 1000000L;
        int rendered = 0;
        try {
            if (configurationPending) {
                int[] drained = new int[] { rendered };
                int configIndex = awaitInput(deadline, drained);
                rendered = drained[0];
                ByteBuffer config = inputBuffers[configIndex];
                config.clear();
                if (codecConfig.length > config.capacity()) {
                    codec.queueInputBuffer(configIndex, 0, 0, 0, 0);
                    throw new DecodeException("codec_config_exceeds_input_buffer");
                }
                config.put(codecConfig);
                codec.queueInputBuffer(configIndex, 0, codecConfig.length, 0,
                        CodecBackend.FLAG_CONFIG);
                configurationPending = false;
            }
            int[] drained = new int[] { rendered };
            int inputIndex = awaitInput(deadline, drained);
            rendered = drained[0];
            ByteBuffer input = inputBuffers[inputIndex];
            input.clear();
            if (accessUnit.length > input.capacity()) {
                codec.queueInputBuffer(inputIndex, 0, 0, presentationTimeUs, 0);
                throw new DecodeException("access_unit_exceeds_codec_input_buffer");
            }
            input.put(accessUnit);
            int flags = containsNalType(accessUnit, 5) ? CodecBackend.FLAG_SYNC : 0;
            codec.queueInputBuffer(inputIndex, 0, accessUnit.length, presentationTimeUs, flags);
            lastQueuedPresentationTimeUs = presentationTimeUs;
            inputAccessUnits++;
            while (true) {
                long remainingNs = deadline - System.nanoTime();
                if (remainingNs <= 0L) break;
                long pollUs = Math.min(CODEC_POLL_US, Math.max(1L, remainingNs / 1000L));
                int outputIndex = codec.dequeueOutputBuffer(outputMeta, pollUs);
                if (outputIndex >= 0) {
                    if (consumeOutputBuffer(outputIndex)) {
                        return rendered + 1;
                    }
                } else if (outputIndex == CodecBackend.INFO_FORMAT_CHANGED) {
                    validateOutputFormat();
                } else if (outputIndex == CodecBackend.INFO_BUFFERS_CHANGED ||
                           outputIndex == CodecBackend.INFO_TRY_AGAIN) {
                    // API17 exposes codec buffers as arrays; no array replacement is needed here.
                }
            }
            return rendered;
        } catch (DecodeException error) {
            throw error;
        } catch (RuntimeException error) {
            throw new DecodeException("mediacodec_decode_failed", error);
        }
    }

    /** Replaces the codec after a stream generation, size, or Surface change. */
    public synchronized void reset(int newWidth, int newHeight, Surface newSurface,
                                   long newGeneration, byte[] newCodecConfig) {
        ensureOpen();
        if (newGeneration <= generation) throw new DecodeException("non_monotonic_decoder_generation");
        releaseCodec();
        configure(newWidth, newHeight, newSurface, newGeneration, newCodecConfig);
    }

    /**
     * Replaces factory seed configuration with the configuration owned by the
     * admitted receiver stream. This is allowed before the first access unit
     * only; a later stream must receive a distinct decoder instance.
     */
    public synchronized boolean configureStream(int newWidth, int newHeight,
            byte[] newCodecConfig, long newStreamGeneration) {
        ensureOpen();
        if (newWidth != width || newHeight != height || newStreamGeneration <= 0 ||
                !validCodecConfig(newCodecConfig)) return false;
        if (streamGeneration == newStreamGeneration)
            return Arrays.equals(codecConfig, newCodecConfig);
        if (streamGeneration != 0 || inputAccessUnits != 0 || outputFrames != 0 ||
                lastQueuedPresentationTimeUs >= 0) return false;
        Surface ownedSurface = surface;
        long ownedGeneration = generation;
        releaseCodec();
        try {
            configure(newWidth, newHeight, ownedSurface, ownedGeneration, newCodecConfig);
            streamGeneration = newStreamGeneration;
            return true;
        } catch (DecodeException failure) {
            return false;
        }
    }

    public synchronized void close() {
        if (closed) return;
        releaseCodec();
        surface = null;
        if (codecConfig != null) Arrays.fill(codecConfig, (byte) 0);
        codecConfig = null;
        generation = 0;
        lastQueuedPresentationTimeUs = -1;
        lastOutputPresentationTimeUs = -1;
        closed = true;
    }

    /** API17 EOS drain. Returns the number of final output buffers submitted to Surface. */
    public synchronized int signalEndOfStream(long presentationTimeUs, long frameGeneration,
                                               long timeoutMs) {
        ensureOpen();
        if (frameGeneration != generation || presentationTimeUs < 0 ||
                presentationTimeUs <= lastQueuedPresentationTimeUs || timeoutMs < 1 || timeoutMs > 5000)
            throw new DecodeException("invalid_end_of_stream");
        long deadline = System.nanoTime() + timeoutMs * 1000000L;
        try {
            int[] drained = new int[] { 0 };
            int inputIndex = awaitInput(deadline, drained);
            codec.queueInputBuffer(inputIndex, 0, 0, presentationTimeUs,
                    CodecBackend.FLAG_EOS);
            lastQueuedPresentationTimeUs = presentationTimeUs;
            int rendered = drained[0];
            boolean ended = false;
            while (!ended) {
                long remainingNs = deadline - System.nanoTime();
                if (remainingNs <= 0L) break;
                long pollUs = Math.min(CODEC_POLL_US, Math.max(1L, remainingNs / 1000L));
                int outputIndex = codec.dequeueOutputBuffer(outputMeta, pollUs);
                if (outputIndex >= 0) {
                    boolean eosFlag = (outputMeta.flags & CodecBackend.FLAG_EOS) != 0;
                    if (consumeOutputBufferForEos(outputIndex)) {
                        rendered++;
                    }
                    ended = eosFlag;
                } else if (outputIndex == CodecBackend.INFO_FORMAT_CHANGED) {
                    validateOutputFormat();
                }
            }
            if (!ended) throw new DecodeException("decoder_eos_timeout");
            return rendered;
        } catch (DecodeException error) { throw error; }
        catch (RuntimeException error) { throw new DecodeException("mediacodec_eos_failed", error); }
    }

    public synchronized long getInputAccessUnitCount() { return inputAccessUnits; }
    public synchronized long getOutputFrameCount() { return outputFrames; }

    private void configure(int newWidth, int newHeight, Surface newSurface, long newGeneration,
                           byte[] newCodecConfig) {
        if (closed || newWidth < 2 || newHeight < 2 || newWidth > 4096 || newHeight > 4096 ||
                (newWidth & 1) != 0 || (newHeight & 1) != 0 ||
                !codecFactory.isSurfaceValid(newSurface) || newGeneration <= 0 ||
                !validCodecConfig(newCodecConfig)) {
            throw new DecodeException("invalid_decoder_configuration");
        }
        CodecBackend candidate = null;
        try {
            candidate = codecFactory.createSurfaceDecoder(newWidth, newHeight, newSurface);
            codec = candidate;
            inputBuffers = candidate.getInputBuffers();
            surface = newSurface;
            generation = newGeneration;
            width = newWidth;
            height = newHeight;
            lastQueuedPresentationTimeUs = -1;
            lastOutputPresentationTimeUs = -1;
            inputAccessUnits = 0;
            outputFrames = 0;
            if (codecConfig != null) Arrays.fill(codecConfig, (byte) 0);
            codecConfig = newCodecConfig.clone();
            started = true;
            configurationPending = true;
        } catch (RuntimeException error) {
            if (candidate != null) {
                try { candidate.stopAndRelease(); } catch (RuntimeException ignored) { }
            }
            codec = null;
            inputBuffers = null;
            started = false;
            configurationPending = false;
            throw new DecodeException("mediacodec_configuration_failed", error);
        }
    }

    private int awaitInput(long deadline, int[] drainedRendered) {
        while (deadline - System.nanoTime() > 0L) {
            int index = codec.dequeueInputBuffer(0L);
            if (index >= 0) return index;
            // Drain ready outputs before blocking so OMX output pool backpressure clears.
            drainedRendered[0] += drainAvailableOutputs(deadline);
            long remainingNs = deadline - System.nanoTime();
            if (remainingNs <= 0L) break;
            long pollUs = Math.min(CODEC_POLL_US, Math.max(1L, remainingNs / 1000L));
            index = codec.dequeueInputBuffer(pollUs);
            if (index >= 0) return index;
            drainedRendered[0] += drainAvailableOutputs(deadline);
        }
        throw new DecodeException("decoder_input_timeout");
    }

    private int drainAvailableOutputs(long deadline) {
        int rendered = 0;
        while (deadline - System.nanoTime() > 0L) {
            int outputIndex = codec.dequeueOutputBuffer(outputMeta, 0L);
            if (outputIndex >= 0) {
                if (consumeOutputBuffer(outputIndex)) rendered++;
            } else if (outputIndex == CodecBackend.INFO_FORMAT_CHANGED) {
                validateOutputFormat();
            } else if (outputIndex == CodecBackend.INFO_BUFFERS_CHANGED) {
                // No output ByteBuffer array retained in Surface mode.
            } else {
                return rendered;
            }
        }
        return rendered;
    }

    private boolean consumeOutputBuffer(int outputIndex) {
        boolean render = outputMeta.size > 0;
        if (render && (outputMeta.presentationTimeUs > lastQueuedPresentationTimeUs ||
                outputMeta.presentationTimeUs <= lastOutputPresentationTimeUs)) {
            try { codec.releaseOutputBuffer(outputIndex, false); }
            catch (RuntimeException ignored) { }
            throw new DecodeException("decoder_timestamp_mismatch");
        }
        codec.releaseOutputBuffer(outputIndex, render);
        if (render) {
            lastOutputPresentationTimeUs = outputMeta.presentationTimeUs;
            outputFrames++;
            return true;
        }
        return false;
    }

    private boolean consumeOutputBufferForEos(int outputIndex) {
        boolean render = outputMeta.size > 0;
        codec.releaseOutputBuffer(outputIndex, render);
        if (render) {
            if (outputMeta.presentationTimeUs > lastOutputPresentationTimeUs) {
                lastOutputPresentationTimeUs = outputMeta.presentationTimeUs;
            }
            outputFrames++;
            return true;
        }
        return false;
    }

    private void validateOutputFormat() {
        codec.readOutputFormat(formatMeta);
        if (!formatMeta.hasWidth || !formatMeta.hasHeight) {
            throw new DecodeException("decoder_output_dimensions_missing");
        }
        int outputWidth = formatMeta.width;
        int outputHeight = formatMeta.height;
        if (outputWidth < 1 || outputHeight < 1 || outputWidth > 4096 || outputHeight > 4096) {
            throw new DecodeException("invalid_decoder_output_dimensions");
        }
        if (outputWidth != width || outputHeight != height) {
            throw new DecodeException("decoder_resolution_changed_without_reset:" +
                    outputWidth + "x" + outputHeight + " expected=" + width + "x" + height);
        }
    }

    private void ensureOpen() {
        if (closed || !started || codec == null || !codecFactory.isSurfaceValid(surface)) {
            throw new DecodeException("decoder_closed_or_surface_lost");
        }
    }

    private void releaseCodec() {
        CodecBackend old = codec;
        codec = null;
        inputBuffers = null;
        started = false;
        if (old == null) return;
        try { old.stopAndRelease(); } catch (RuntimeException ignored) { }
    }

    private static boolean validAccessUnit(byte[] data) {
        if (data.length < 5 || startCodeLength(data, 0) == 0) return false;
        boolean hasVcl = false;
        int position = 0;
        while (position < data.length) {
            int start = findStartCode(data, position);
            if (start != position) return false;
            int nalStart = start + startCodeLength(data, start);
            if (nalStart >= data.length) return false;
            int next = findStartCode(data, nalStart);
            int end = next < 0 ? data.length : next;
            while (end > nalStart && data[end - 1] == 0) end--;
            if (end <= nalStart) return false;
            int header = data[nalStart] & 255;
            int type = header & 31;
            if ((header & 128) != 0 || type == 0 || type >= 24) return false;
            if ((type >= 1 && type <= 5) || type == 19 || type == 20 || type == 21) hasVcl = true;
            position = next < 0 ? data.length : next;
        }
        return hasVcl;
    }

    static boolean isValidAccessUnitForTest(byte[] data) { return validAccessUnit(data); }

    /** Extracts Annex-B SPS/PPS into MediaCodec's API17 csd-0 input. */
    public static byte[] extractCodecConfig(byte[] annexB) {
        if (annexB == null || annexB.length == 0 || annexB.length > MAX_ACCESS_UNIT_BYTES)
            throw new DecodeException("invalid_h264_configuration");
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        boolean sps = false, pps = false;
        int position = 0;
        while (position < annexB.length) {
            int start = findStartCode(annexB, position);
            if (start < 0) break;
            int prefix = startCodeLength(annexB, start);
            int nalStart = start + prefix;
            int next = findStartCode(annexB, nalStart);
            int end = next < 0 ? annexB.length : next;
            while (end > nalStart && annexB[end - 1] == 0) end--;
            if (end > nalStart) {
                int type = annexB[nalStart] & 31;
                if (type == 7 || type == 8) {
                    out.write(0); out.write(0); out.write(0); out.write(1);
                    out.write(annexB, nalStart, end - nalStart);
                    if (type == 7) sps = true;
                    if (type == 8) pps = true;
                }
            }
            position = end;
        }
        byte[] config = out.toByteArray();
        if (!sps || !pps || config.length > 65536)
            throw new DecodeException("h264_sps_pps_required");
        return config;
    }

    /** Extracts IDR slices from a fixture/transport access unit without parser guessing. */
    public static byte[] extractIdrAccessUnit(byte[] annexB) {
        if (annexB == null || annexB.length == 0 || annexB.length > MAX_ACCESS_UNIT_BYTES)
            throw new DecodeException("invalid_h264_access_unit");
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        int position = 0;
        while (position < annexB.length) {
            int start = findStartCode(annexB, position);
            if (start < 0) break;
            int prefix = startCodeLength(annexB, start);
            int nalStart = start + prefix;
            int next = findStartCode(annexB, nalStart);
            int end = next < 0 ? annexB.length : next;
            while (end > nalStart && annexB[end - 1] == 0) end--;
            if (end > nalStart && (annexB[nalStart] & 31) == 5) {
                out.write(0); out.write(0); out.write(0); out.write(1);
                out.write(annexB, nalStart, end - nalStart);
            }
            position = end;
        }
        byte[] idr = out.toByteArray();
        if (idr.length == 0) throw new DecodeException("h264_idr_required");
        return idr;
    }

    /** Splits the single-slice synthetic fixtures into bounded VCL access units. */
    public static byte[][] extractVclFrames(byte[] annexB) {
        if (annexB == null || annexB.length == 0 || annexB.length > MAX_ACCESS_UNIT_BYTES)
            throw new DecodeException("invalid_h264_access_unit");
        java.util.ArrayList<byte[]> frames = new java.util.ArrayList<byte[]>();
        int position = 0;
        while (position < annexB.length) {
            int start = findStartCode(annexB, position);
            if (start < 0) break;
            int nalStart = start + startCodeLength(annexB, start);
            int next = findStartCode(annexB, nalStart);
            int end = next < 0 ? annexB.length : next;
            if (end > nalStart) {
                int type = annexB[nalStart] & 31;
                if (type == 1 || type == 5) {
                    ByteArrayOutputStream frame = new ByteArrayOutputStream();
                    frame.write(0); frame.write(0); frame.write(0); frame.write(1);
                    frame.write(annexB, nalStart, end - nalStart);
                    frames.add(frame.toByteArray());
                }
            }
            position = end;
        }
        if (frames.isEmpty() || (frames.get(0)[4] & 31) != 5)
            throw new DecodeException("h264_initial_idr_required");
        return frames.toArray(new byte[frames.size()][]);
    }

    private static boolean validCodecConfig(byte[] data) {
        if (data == null || data.length < 8 || data.length > 65536) return false;
        try { return extractCodecConfig(data).length == data.length; }
        catch (DecodeException invalid) { return false; }
    }

    private static boolean containsNalType(byte[] data, int expected) {
        int position = 0;
        while (position < data.length) {
            int start = findStartCode(data, position);
            if (start < 0) return false;
            int nalStart = start + startCodeLength(data, start);
            if (nalStart < data.length && (data[nalStart] & 31) == expected) return true;
            position = nalStart;
        }
        return false;
    }

    private static int findStartCode(byte[] data, int from) {
        for (int i = Math.max(0, from); i + 3 <= data.length; i++)
            if (startCodeLength(data, i) != 0) return i;
        return -1;
    }

    private static int startCodeLength(byte[] data, int index) {
        if (index + 4 <= data.length && data[index] == 0 && data[index + 1] == 0 &&
                data[index + 2] == 0 && data[index + 3] == 1) return 4;
        if (index + 3 <= data.length && data[index] == 0 && data[index + 1] == 0 &&
                data[index + 2] == 1) return 3;
        return 0;
    }

    static final class OutputMeta {
        int offset;
        int size;
        long presentationTimeUs;
        int flags;
    }

    static final class FormatMeta {
        boolean hasWidth;
        boolean hasHeight;
        int width;
        int height;
        boolean hasColorFormat;
        int colorFormat;
        boolean hasStride;
        int stride;
        boolean hasSliceHeight;
        int sliceHeight;
        int cropFieldCount;
        int cropLeft;
        int cropTop;
        int cropRight;
        int cropBottom;

        void reset() {
            hasWidth = false;
            hasHeight = false;
            width = 0;
            height = 0;
            hasColorFormat = false;
            colorFormat = -1;
            hasStride = false;
            stride = 0;
            hasSliceHeight = false;
            sliceHeight = 0;
            cropFieldCount = 0;
            cropLeft = 0;
            cropTop = 0;
            cropRight = 0;
            cropBottom = 0;
        }
    }

    interface CodecBackend {
        int INFO_TRY_AGAIN = -1;
        int INFO_FORMAT_CHANGED = -2;
        int INFO_BUFFERS_CHANGED = -3;
        int FLAG_SYNC = 1;
        int FLAG_CONFIG = 2;
        int FLAG_EOS = 4;

        ByteBuffer[] getInputBuffers();
        ByteBuffer[] getOutputBuffers();
        int dequeueInputBuffer(long timeoutUs);
        void queueInputBuffer(int index, int offset, int size, long presentationTimeUs, int flags);
        int dequeueOutputBuffer(OutputMeta meta, long timeoutUs);
        void releaseOutputBuffer(int index, boolean render);
        void readOutputFormat(FormatMeta meta);
        void stopAndRelease();
    }

    interface CodecFactory {
        boolean isSurfaceValid(Surface surface);
        CodecBackend createSurfaceDecoder(int width, int height, Surface surface);
        CodecBackend createBufferDecoder(int width, int height);
        void logInfo(String tag, String message);
        void logError(String tag, String message);
    }

    static final CodecFactory DEFAULT_CODEC_FACTORY = new CodecFactory() {
        public boolean isSurfaceValid(Surface surface) {
            return surface != null && surface.isValid();
        }
        public CodecBackend createSurfaceDecoder(int width, int height, Surface surface) {
            return createPlatformDecoder(width, height, surface);
        }
        public CodecBackend createBufferDecoder(int width, int height) {
            return createPlatformDecoder(width, height, null);
        }
        public void logInfo(String tag, String message) { Log.i(tag, message); }
        public void logError(String tag, String message) { Log.e(tag, message); }
    };

    private static CodecBackend createPlatformDecoder(int width, int height, Surface surface) {
        MediaFormat format = MediaFormat.createVideoFormat("video/avc", width, height);
        format.setInteger(MediaFormat.KEY_MAX_INPUT_SIZE, MAX_ACCESS_UNIT_BYTES);
        MediaCodec mediaCodec = MediaCodec.createDecoderByType("video/avc");
        boolean started = false;
        try {
            mediaCodec.configure(format, surface, null, 0);
            mediaCodec.start();
            started = true;
            return new PlatformCodecBackend(mediaCodec);
        } catch (RuntimeException failure) {
            if (started) {
                try { mediaCodec.stop(); } catch (RuntimeException ignored) { }
            }
            try { mediaCodec.release(); } catch (RuntimeException ignored) { }
            throw failure;
        }
    }

    private static final class PlatformCodecBackend implements CodecBackend {
        private final MediaCodec codec;
        private final MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();

        PlatformCodecBackend(MediaCodec codec) { this.codec = codec; }
        public ByteBuffer[] getInputBuffers() { return codec.getInputBuffers(); }
        public ByteBuffer[] getOutputBuffers() { return codec.getOutputBuffers(); }
        public int dequeueInputBuffer(long timeoutUs) { return codec.dequeueInputBuffer(timeoutUs); }

        public void queueInputBuffer(int index, int offset, int size, long presentationTimeUs, int flags) {
            int nativeFlags = 0;
            if ((flags & FLAG_SYNC) != 0) nativeFlags |= MediaCodec.BUFFER_FLAG_SYNC_FRAME;
            if ((flags & FLAG_CONFIG) != 0) nativeFlags |= MediaCodec.BUFFER_FLAG_CODEC_CONFIG;
            if ((flags & FLAG_EOS) != 0) nativeFlags |= MediaCodec.BUFFER_FLAG_END_OF_STREAM;
            codec.queueInputBuffer(index, offset, size, presentationTimeUs, nativeFlags);
        }

        public int dequeueOutputBuffer(OutputMeta meta, long timeoutUs) {
            int res = codec.dequeueOutputBuffer(info, timeoutUs);
            if (res >= 0) {
                meta.offset = info.offset;
                meta.size = info.size;
                meta.presentationTimeUs = info.presentationTimeUs;
                int normalizedFlags = 0;
                if ((info.flags & MediaCodec.BUFFER_FLAG_END_OF_STREAM) != 0) {
                    normalizedFlags |= FLAG_EOS;
                }
                meta.flags = normalizedFlags;
                return res;
            }
            if (res == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) return INFO_FORMAT_CHANGED;
            if (res == MediaCodec.INFO_OUTPUT_BUFFERS_CHANGED) return INFO_BUFFERS_CHANGED;
            return INFO_TRY_AGAIN;
        }

        public void releaseOutputBuffer(int index, boolean render) { codec.releaseOutputBuffer(index, render); }

        public void readOutputFormat(FormatMeta meta) {
            meta.reset();
            MediaFormat format = codec.getOutputFormat();
            meta.hasWidth = format.containsKey(MediaFormat.KEY_WIDTH);
            if (meta.hasWidth) meta.width = format.getInteger(MediaFormat.KEY_WIDTH);
            meta.hasHeight = format.containsKey(MediaFormat.KEY_HEIGHT);
            if (meta.hasHeight) meta.height = format.getInteger(MediaFormat.KEY_HEIGHT);
            meta.hasColorFormat = format.containsKey(MediaFormat.KEY_COLOR_FORMAT);
            if (meta.hasColorFormat) meta.colorFormat = format.getInteger(MediaFormat.KEY_COLOR_FORMAT);
            meta.hasStride = format.containsKey("stride");
            if (meta.hasStride) meta.stride = format.getInteger("stride");
            meta.hasSliceHeight = format.containsKey("slice-height");
            if (meta.hasSliceHeight) meta.sliceHeight = format.getInteger("slice-height");
            String[] cropKeys = { "crop-left", "crop-top", "crop-right", "crop-bottom" };
            int present = 0;
            for (String key : cropKeys) if (format.containsKey(key)) present++;
            meta.cropFieldCount = present;
            if (present == cropKeys.length) {
                meta.cropLeft = format.getInteger("crop-left");
                meta.cropTop = format.getInteger("crop-top");
                meta.cropRight = format.getInteger("crop-right");
                meta.cropBottom = format.getInteger("crop-bottom");
            }
        }

        public void stopAndRelease() {
            try { codec.stop(); } catch (RuntimeException ignored) { }
            try { codec.release(); } catch (RuntimeException ignored) { }
        }
    }

    public static final class DecodeException extends RuntimeException {
        private static final long serialVersionUID = 1L;
        DecodeException(String code) { super(code); }
        DecodeException(String code, Throwable cause) { super(code, cause); }
    }
}
