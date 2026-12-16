package org.claritylink.renderer;

/**
 * Configurable navigation-only display geometry for offline API 17 development.
 * The default is derived from CivicAltScreen and is not a qualified Clarity profile.
 */
public final class NavigationDisplayProfile {
    public static final int LOGICAL_WIDTH = 800;
    public static final int LOGICAL_HEIGHT = 480;
    public static final int MAX_TARGET_FPS = 60;

    public final int left;
    public final int top;
    public final int width;
    public final int height;
    public final int targetFramesPerSecond;

    public NavigationDisplayProfile(int left, int top, int width, int height,
            int targetFramesPerSecond) {
        if (left < 0 || top < 0 || width <= 0 || height <= 0 ||
                (long) left + width > LOGICAL_WIDTH ||
                (long) top + height > LOGICAL_HEIGHT) {
            throw new IllegalArgumentException("navigation region must fit the 800x480 logical display");
        }
        if (targetFramesPerSecond <= 0 || targetFramesPerSecond > MAX_TARGET_FPS) {
            throw new IllegalArgumentException("target frame rate must be in 1..60 FPS");
        }
        this.left = left;
        this.top = top;
        this.width = width;
        this.height = height;
        this.targetFramesPerSecond = targetFramesPerSecond;
    }

    public static NavigationDisplayProfile provisionalCivic() {
        return new NavigationDisplayProfile(0, 20, 584, 192, 60);
    }

}
