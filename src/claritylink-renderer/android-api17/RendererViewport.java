package org.claritylink.renderer;

import android.graphics.Canvas;
import android.graphics.Rect;
import android.graphics.Region;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

/** Synthetic-only logical Display 1 geometry; physical cluster dimensions remain unknown. */
public final class RendererViewport {
    public static final int LOGICAL_WIDTH = 800;
    public static final int LOGICAL_HEIGHT = 480;
    public static final String SYNTHETIC_TEST_ONLY = "SYNTHETIC_TEST_ONLY";
    private static final int MAX_PROTECTED_REGIONS = 32;

    public static final class Bounds {
        public final int left;
        public final int top;
        public final int right;
        public final int bottom;

        public Bounds(int left, int top, int right, int bottom) {
            if (left < 0 || top < 0 || right <= left || bottom <= top ||
                    right > LOGICAL_WIDTH || bottom > LOGICAL_HEIGHT) {
                throw new IllegalArgumentException("viewport bounds outside synthetic logical canvas");
            }
            this.left = left;
            this.top = top;
            this.right = right;
            this.bottom = bottom;
        }
    }

    /** Caller-supplied, owned test metadata only. Never query a factory app. */
    public static final class Track {
        public final String title, artist;
        public final int elapsed, duration, side;
        private final int[] artwork;
        public Track(String title, String artist, int elapsed, int duration, int side, int[] pixels) {
            if (title == null || artist == null || title.length() > 128 || artist.length() > 128 ||
                    elapsed < 0 || duration <= 0 || elapsed > duration || side < 1 || side > 256 ||
                    pixels == null || pixels.length != side * side)
                throw new IllegalArgumentException("invalid fixture metadata");
            this.title = title;
            this.artist = artist;
            this.elapsed = elapsed;
            this.duration = duration;
            this.side = side;
            artwork = pixels.clone();
        }
        int pixel(int index) { return artwork[index]; }
        void drawArt(Canvas canvas, int size) {
            canvas.scale((float) size / side, (float) size / side);
            canvas.drawBitmap(artwork, 0, side, 0, 0, side, side, true, null);
        }
    }

    public enum Edge { LEFT, RIGHT, TOP, BOTTOM }

    /** An immutable, validated split inside the existing safe area. */
    public static final class Panel {
        public final Track track;
        public final Bounds area, navigation;
        public final int font, art, alpha;
        public final boolean night;
        private Panel(Bounds b, Track track, Edge edge, int extent, int font,
                      int art, int alpha, boolean night) {
            if (track == null || edge == null || extent <= 0 || extent > LOGICAL_WIDTH ||
                    font < 10 || font > 40 || art < 16 || art > 256 || alpha < 0 || alpha > 255)
                throw new IllegalArgumentException("invalid panel style");
            int l = b.left, t = b.top, r = b.right, d = b.bottom;
            switch (edge) {
                case LEFT: area = new Bounds(l, t, l + extent, d); l += extent; break;
                case RIGHT: area = new Bounds(r - extent, t, r, d); r -= extent; break;
                case TOP: area = new Bounds(l, t, r, t + extent); t += extent; break;
                default: area = new Bounds(l, d - extent, r, d); d -= extent;
            }
            navigation = new Bounds(l, t, r, d);
            if (r - l < 64 || d - t < 64 || area.right - area.left < art + 9 * font + 24 ||
                    area.bottom - area.top < Math.max(art, 4 * font) + 16)
                throw new IllegalArgumentException("insufficient panel or navigation space");
            this.track = track;
            this.font = font;
            this.art = art;
            this.alpha = alpha;
            this.night = night;
        }
    }

    public final Panel panel;
    public RendererViewport withPanel(Track track, Edge edge, int extent, int font,
                                      int art, int alpha, boolean night) {
        return new RendererViewport(this, new Panel(safeArea, track, edge, extent, font,
                                                    art, alpha, night));
    }

    /** Insets can only reduce the currently admitted safe rectangle. */
    public RendererViewport inset(int x, int y) {
        if (x < 0 || y < 0 || x >= LOGICAL_WIDTH || y >= LOGICAL_HEIGHT)
            throw new IllegalArgumentException("invalid margins");
        Bounds b = safeArea;
        return new RendererViewport(viewArea, new Bounds(b.left + x, b.top + y,
                b.right - x, b.bottom - y), protectedRegions, SYNTHETIC_TEST_ONLY);
    }

    public RendererViewport navigationOnly() {
        return panel == null ? this : new RendererViewport(this, null);
    }

    private RendererViewport(RendererViewport base, Panel next) {
        viewArea = base.viewArea;
        safeArea = base.safeArea;
        protectedRegions = base.protectedRegions;
        panel = next;
    }

    private final Bounds safeArea;
    private final Bounds viewArea;
    private final List<Bounds> protectedRegions;

    public RendererViewport(Bounds safeArea, List<Bounds> protectedRegions, String provenance) {
        this(new Bounds(0, 0, LOGICAL_WIDTH, LOGICAL_HEIGHT), safeArea, protectedRegions, provenance);
    }

    public RendererViewport(Bounds viewArea, Bounds safeArea, List<Bounds> protectedRegions,
            String provenance) {
        if (!SYNTHETIC_TEST_ONLY.equals(provenance) || viewArea == null || safeArea == null ||
                protectedRegions == null || protectedRegions.size() > MAX_PROTECTED_REGIONS) {
            throw new IllegalArgumentException("synthetic viewport provenance and bounded regions required");
        }
        if (!contains(viewArea, safeArea))
            throw new IllegalArgumentException("safe area must fit inside the ViewArea");
        ArrayList<Bounds> copy = new ArrayList<Bounds>(protectedRegions.size());
        for (Bounds bounds : protectedRegions) {
            if (bounds == null) throw new IllegalArgumentException("null protected region");
            copy.add(bounds);
        }
        panel = null;
        this.viewArea = viewArea;
        this.safeArea = safeArea;
        this.protectedRegions = Collections.unmodifiableList(copy);
    }

    public static RendererViewport fullCanvasTestOnly() {
        return new RendererViewport(new Bounds(0, 0, LOGICAL_WIDTH, LOGICAL_HEIGHT),
                Collections.<Bounds>emptyList(), SYNTHETIC_TEST_ONLY);
    }

    public Bounds safeArea() { return safeArea; }
    public Bounds viewArea() { return viewArea; }

    private static boolean contains(Bounds outer, Bounds inner) {
        return inner.left >= outer.left && inner.top >= outer.top &&
                inner.right <= outer.right && inner.bottom <= outer.bottom;
    }

    /** Scales excluded rectangles outward so no protected source pixel is exposed. */
    public Rect scaled(Bounds bounds, int viewWidth, int viewHeight) {
        if (bounds == null || viewWidth <= 0 || viewHeight <= 0)
            throw new IllegalArgumentException("positive view size required");
        int left = (int) (((long) bounds.left * viewWidth) / LOGICAL_WIDTH);
        int top = (int) (((long) bounds.top * viewHeight) / LOGICAL_HEIGHT);
        int right = (int) ((((long) bounds.right * viewWidth) + LOGICAL_WIDTH - 1) / LOGICAL_WIDTH);
        int bottom = (int) ((((long) bounds.bottom * viewHeight) + LOGICAL_HEIGHT - 1) / LOGICAL_HEIGHT);
        return new Rect(left, top, right, bottom);
    }

    /** Scales the allowed safe area inward so fractional edges never admit outside pixels. */
    public Rect scaledSafeArea(int viewWidth, int viewHeight) {
        return scaledInside(safeArea, viewWidth, viewHeight);
    }

    Rect scaledInside(Bounds safeArea, int viewWidth, int viewHeight) {
        if (viewWidth <= 0 || viewHeight <= 0)
            throw new IllegalArgumentException("positive view size required");
        int left = (int) ((((long) safeArea.left * viewWidth) + LOGICAL_WIDTH - 1) / LOGICAL_WIDTH);
        int top = (int) ((((long) safeArea.top * viewHeight) + LOGICAL_HEIGHT - 1) / LOGICAL_HEIGHT);
        int right = (int) (((long) safeArea.right * viewWidth) / LOGICAL_WIDTH);
        int bottom = (int) (((long) safeArea.bottom * viewHeight) / LOGICAL_HEIGHT);
        return new Rect(left, top, right, bottom);
    }

    /** Clips the Canvas to the supplied synthetic safe area and subtracts protected rectangles. */
    public boolean clip(Canvas canvas, int viewWidth, int viewHeight) {
        if (canvas == null || viewWidth <= 0 || viewHeight <= 0)
            throw new IllegalArgumentException("canvas and positive view size required");
        if (!canvas.clipRect(scaled(viewArea, viewWidth, viewHeight)) ||
                !canvas.clipRect(scaledSafeArea(viewWidth, viewHeight))) return false;
        for (Bounds bounds : protectedRegions) {
            if (!canvas.clipRect(scaled(bounds, viewWidth, viewHeight), Region.Op.DIFFERENCE)) return false;
        }
        return true;
    }
}
