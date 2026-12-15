package org.claritylink.renderer;

import java.util.Collections;
import org.claritylink.renderer.RendererViewport.Bounds;
import org.claritylink.renderer.RendererViewport.Edge;
import org.claritylink.renderer.RendererViewport.Track;

public final class NavigationLayoutTest {
    private static void check(boolean value) {
        if (!value) throw new AssertionError();
    }

    public static void main(String[] args) {
        RendererViewport current = new RendererViewport(new Bounds(40, 20, 760, 420),
                Collections.<Bounds>emptyList(), RendererViewport.SYNTHETIC_TEST_ONLY);
        int[] pixels = {0xff005599, 0xff55aa99, 0xff8899cc, 0xff112233};
        Track track = new Track("Night train", "Station", 49, 185, 2, pixels);
        pixels[0] = 0;
        check(track.pixel(0) == 0xff005599 && current.panel == null);
        for (Edge edge : Edge.values()) {
            boolean vertical = edge == Edge.LEFT || edge == Edge.RIGHT;
            current = current.withPanel(track, edge, vertical ? 240 : 100,
                                        16, 64, 180, vertical);
            Bounds a = current.panel.area, n = current.panel.navigation;
            check(a.right <= n.left || n.right <= a.left || a.bottom <= n.top || n.bottom <= a.top);
            check((a.right - a.left) * (a.bottom - a.top) +
                  (n.right - n.left) * (n.bottom - n.top) == 720 * 400);
        }
        Bounds inset = current.inset(5, 10).safeArea();
        check(inset.left == 45 && inset.right == 755 && inset.top == 30 && inset.bottom == 410);
        for (int margin : new int[]{-1, 360, Integer.MAX_VALUE}) {
            try {
                current.inset(margin, 0);
                throw new AssertionError("out-of-bounds margin");
            } catch (IllegalArgumentException expected) { check(current.safeArea().left == 40); }
        }
        RendererViewport good = current;
        for (int[] bad : new int[][] {{720,16,48,100},{100,16,48,100},{240,0,48,100},
                {240,16,400,100},{240,16,48,-1},{240,16,48,256},{Integer.MAX_VALUE,16,48,100}}) {
            try {
                current = current.withPanel(track, Edge.RIGHT, bad[0], bad[1], bad[2], bad[3], false);
                throw new AssertionError("invalid layout accepted");
            } catch (IllegalArgumentException expected) { check(current == good); }
        }
        try {
            new Track("Invalid", "", 99, 10, 2, pixels);
            throw new AssertionError("invalid progress");
        } catch (IllegalArgumentException expected) { check(current == good); }
        check(current.navigationOnly().panel == null && current.navigationOnly().safeArea() == good.safeArea());
        System.out.println("NAVIGATION_LAYOUT_PASS four_edges last_good navigation_only owned_art");
    }
}
