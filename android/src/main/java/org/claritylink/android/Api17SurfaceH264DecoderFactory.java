package org.claritylink.android;

import android.view.Surface;

/** Creates one API17 Surface decoder per admitted stream in the isolated lab pipeline. */
public final class Api17SurfaceH264DecoderFactory {
    private final Surface primarySurface;
    private final Surface secondarySurface;
    private final int primaryWidth, primaryHeight, secondaryWidth, secondaryHeight;
    private final byte[] primaryConfig, secondaryConfig;
    private Api17SurfaceH264Decoder primaryDecoder, secondaryDecoder;

    public Api17SurfaceH264DecoderFactory(Surface primary, int primaryWidth, int primaryHeight,
            byte[] primaryConfig, Surface secondary, int secondaryWidth, int secondaryHeight,
            byte[] secondaryConfig) {
        this.primarySurface = primary; this.secondarySurface = secondary;
        this.primaryWidth = primaryWidth; this.primaryHeight = primaryHeight;
        this.secondaryWidth = secondaryWidth; this.secondaryHeight = secondaryHeight;
        this.primaryConfig = primaryConfig.clone(); this.secondaryConfig = secondaryConfig.clone();
    }

    /** JNI-only stream factory. Type values follow the receiver's Type110/Type111 contract. */
    public synchronized Api17SurfaceH264Decoder create(int type, long generation) {
        final int index;
        if (type == 110) index = 0;
        else if (type == 111) index = 1;
        else throw new IllegalArgumentException("unknown stream type");
        Surface surface = index == 0 ? primarySurface : secondarySurface;
        Api17SurfaceH264Decoder decoder = new Api17SurfaceH264Decoder(
                index == 0 ? primaryWidth : secondaryWidth,
                index == 0 ? primaryHeight : secondaryHeight, surface, generation,
                index == 0 ? primaryConfig : secondaryConfig);
        if (index == 0) primaryDecoder = decoder; else secondaryDecoder = decoder;
        return decoder;
    }

    public synchronized long inputCount(int type) {
        Api17SurfaceH264Decoder d = type == 110 ? primaryDecoder : secondaryDecoder;
        return d == null ? 0 : d.getInputAccessUnitCount();
    }
    public synchronized long outputCount(int type) {
        Api17SurfaceH264Decoder d = type == 110 ? primaryDecoder : secondaryDecoder;
        return d == null ? 0 : d.getOutputFrameCount();
    }
}
