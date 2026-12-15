package org.claritylink.android;

import android.view.Surface;

/** Narrow JNI facade. Handles are validated registry IDs, never native pointers. */
public final class NativeBridge {
    static { System.loadLibrary("claritylink_android"); }
    private NativeBridge() {}
    public static native long nativeAttachSurface(Surface surface, long generation, int stream, long token);
    public static native void nativeReleaseSurface(long surfaceHandle);
    public static native void nativeClearSurface(long surfaceHandle, long generation);
    public static native long nativeCreateReceiver(long generation, long primarySurface,
                                                    long secondarySurface, boolean explicitLabMode);
    /** API17 MediaCodec injection; accepted only for explicit synthetic laboratory sessions. */
    public static native long nativeCreateReceiverWithMediaCodecs(long generation, long primarySurface,
            long secondarySurface, Api17SurfaceH264DecoderFactory decoderFactory, boolean explicitLabMode);
    public static native boolean nativeSetup(long receiverHandle, long generation, int primaryConnectionId,
                                             int secondaryConnectionId, boolean includeSecondary);
    /** Negotiated-format setup is restricted to explicit API17 laboratory receivers. */
    public static native boolean nativeTestSetupWithFormat(long receiverHandle, long generation,
            int primaryConnectionId, int primaryWidth, int primaryHeight,
            int secondaryConnectionId, int secondaryWidth, int secondaryHeight,
            boolean includeSecondary);
    public static native boolean nativeTestSetupStreamWithFormat(long receiverHandle, long generation,
            int stream, int connectionId, int width, int height);
    /** Explicit synthetic test envelope. Production CarPlay transport never calls this method. */
    public static native boolean nativeTestIngestSyntheticPacket(long receiverHandle, long generation, byte[] packet);
    public static native boolean nativeTestIngestSyntheticPacketAt(long receiverHandle, long generation,
            byte[] packet, long presentationTimeUs);
    /** Runs an owned access unit through the bounded provider handoff in explicit lab mode. */
    public static native boolean nativeTestProviderIngestAt(long receiverHandle, long generation,
            byte[] codecConfiguration, byte[] packet, long presentationTimeUs,
            int width, int height, long streamGeneration);
    /** Diagnostic build only. Model setup delivery, then a separate fixture peer event. */
    static native boolean nativeTestSecondaryEvent(long receiverHandle, long generation,
            int connection, long child, boolean peerReady);
    public static native boolean nativeTestProviderEnd(long receiverHandle, int stream,
            long streamGeneration, long presentationTimeUs);
    /** Synchronously retires the synthetic Type111 binding before its Surface is released. */
    public static native boolean nativeTestProviderCloseSecondary(long receiverHandle,
            long streamGeneration);
    /** Test-only stable identity for verifying persistent provider ownership in API17 lab runs. */
    public static native long nativeTestProviderIdentity(long receiverHandle);
    public static native boolean nativeSetupStream(long receiverHandle, long generation, int stream, int connectionId);
    public static native boolean nativeSignalEndOfStream(long receiverHandle, long generation, int stream,
            long presentationTimeUs);
    public static native void nativeDisconnect(long receiverHandle);
    public static native void nativeReleaseReceiver(long receiverHandle);
    /** Present only in explicitly built R7C2 test artifacts. */
    public static native long[] nativeDebugResourceCounts();
}
