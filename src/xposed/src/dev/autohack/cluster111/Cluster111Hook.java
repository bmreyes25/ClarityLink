package dev.autohack.cluster111;

import android.app.Activity;
import android.app.Application;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.PixelFormat;
import android.graphics.Shader;
import android.hardware.display.DisplayManager;
import android.media.MediaCodec;
import android.media.MediaFormat;
import android.net.LocalSocket;
import android.net.LocalSocketAddress;
import android.os.Handler;
import android.os.Looper;
import android.view.Display;
import android.view.Gravity;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowManager;
import android.widget.AbsoluteLayout;
import de.robv.android.xposed.IXposedHookZygoteInit;
import de.robv.android.xposed.XC_MethodHook;
import de.robv.android.xposed.XposedBridge;
import java.io.BufferedInputStream;
import java.io.BufferedReader;
import java.io.DataInputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.FileReader;
import java.io.IOException;
import java.lang.reflect.Method;
import java.nio.ByteBuffer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Map;
import java.util.Properties;
import java.util.WeakHashMap;

/**
 * Xposed entry point, loaded by Honda Hack's XposedBridge from package
 * cn.autohack.coolui. Hooks the Clarity externaldisplay process so the
 * CarPlay Type111 map from the jmcs hook is shown on the navigation page of
 * the instrument cluster (Display 1).
 *
 * Adapted from CivicAltScreen's Cluster111Hook without its music player
 * (Now Playing overlay, steering-wheel menu, hot-reload renderer) and without
 * its factory popup suppression: steering-switch, volume and track feedback
 * are left entirely to the factory.
 */
@SuppressWarnings("deprecation")
public final class Cluster111Hook implements IXposedHookZygoteInit {
    private static final String DISPLAY_PACKAGE = "com.mitsubishielectric.ada.app.externaldisplay";
    private static final String SCREEN_CONTROLLER =
            DISPLAY_PACKAGE + ".contents.turnbyturn.ContentsTurnByTurnBase$MainScreenControl";

    private static boolean registered = false;

    @Override
    public void initZygote(StartupParam parameter) throws NoSuchMethodException {
        Method attach = Application.class.getDeclaredMethod("attach", Context.class);
        XposedBridge.hookMethod(attach, new XC_MethodHook() {
            @Override
            protected void afterHookedMethod(MethodHookParam hook) {
                Context context = (Context) hook.args[0];
                if (hook.hasThrowable() || context == null) return;
                String pkg = context.getPackageName();
                if (DISPLAY_PACKAGE.equals(pkg)) {
                    register(context);
                } else if (CameraGuard.CAMERA_PACKAGE.equals(pkg) || CameraGuard.CARPLAY_PACKAGE.equals(pkg)) {
                    CameraGuard.installReporter(pkg);
                } else if (BroadcastGuard.MCSERVICE_PACKAGE.equals(pkg)) {
                    BroadcastGuard.install(context);
                }
            }
        });
    }

    private static synchronized void register(Context context) {
        if (registered) return;
        registered = true;
        ClusterLog.init(context);
        ClusterLog.log("externaldisplay attached");
        ClassLoader loader = context.getClassLoader();
        try {
            hookMainScreen(loader);
            ClusterLog.log("hooked MainScreenControl.showMainScreenCommon; " + SystemStats.snapshot());
            CameraGuard.listen(context);
            SiriPromptSuppressor.install(loader);
        } catch (Throwable t) {
            // Without the page hook nothing else is useful; leave the factory UI alone.
            ClusterLog.log("MainScreenControl hook failed, module inactive: " + t);
        }
    }

    private static void hookMainScreen(ClassLoader loader) throws Exception {
        Class<?> controller = loader.loadClass(SCREEN_CONTROLLER);
        Method showScreen = controller.getDeclaredMethod("showMainScreenCommon", int.class);
        final Method getView = controller.getDeclaredMethod("getMainScreenView", int.class);
        getView.setAccessible(true);
        XposedBridge.hookMethod(showScreen, new XC_MethodHook() {
            @Override
            protected void afterHookedMethod(MethodHookParam hook) throws Throwable {
                if (hook.hasThrowable()) return;
                int screenId = (Integer) hook.args[0];
                if (!ClusterPage.isNavScreen(screenId)) return;
                Object view = getView.invoke(hook.thisObject, screenId);
                if (!(view instanceof AbsoluteLayout)) {
                    ClusterLog.log("screen " + screenId + " view is not AbsoluteLayout: " + view);
                    return;
                }
                ClusterPage.onNavScreenShown((AbsoluteLayout) view);
                StreamClient.startOnce();
            }
        });
    }

    /** Append-only diagnostic log in the externaldisplay files dir, capped in size. */
    static final class ClusterLog {
        private static final String FILE_NAME = "cluster111.log";
        private static final long MAX_BYTES = 1024L * 1024L;
        private static volatile Context context;

        private ClusterLog() {}

        static void init(Context ctx) {
            context = ctx;
        }

        static void log(String msg) {
            Context ctx = context;
            if (ctx == null) return;
            try {
                File f = new File(ctx.getFilesDir(), FILE_NAME);
                boolean append = f.length() < MAX_BYTES;
                FileOutputStream out = new FileOutputStream(f, append);
                try {
                    out.write((System.currentTimeMillis() + " " + msg + "\n").getBytes("UTF-8"));
                } finally {
                    out.close();
                }
            } catch (Throwable ignored) {
                // Logging must never disturb the factory display process.
            }
        }
    }

    /**
     * Immutable placement of the Type111 map inside the factory navigation page.
     *
     * Coordinates are relative to the navigation page's AbsoluteLayout on Display 1
     * (Clarity layouts mm_51_05_01_1/2). Defaults follow the Civic geometry and the
     * HondaHack Clarity casting window (584x191 at y=24); calibrate on the car with
     * /data/local/tmp/np_style.cfg. Changes apply on the next stream start.
     */
    static final class ClusterConfig {
        static final String PATH = "/data/local/tmp/np_style.cfg";
        static final int PAGE_WIDTH = 584;
        static final int PAGE_HEIGHT = 215;
        static final int DEFAULT_MAP_X = 0;
        static final int DEFAULT_MAP_Y = 20;
        static final int DEFAULT_MAP_WIDTH = 584;
        static final int DEFAULT_MAP_HEIGHT = 192;
        static final int DEFAULT_FADE_H = 0;
        static final int DEFAULT_SIDE_FADE_W = 0;

        final int mapX;
        final int mapY;
        final int mapWidth;
        final int mapHeight;
        final int fadeHeight;
        final int sideFadeWidth;

        private ClusterConfig(int mapX, int mapY, int mapWidth, int mapHeight, int fadeHeight, int sideFadeWidth) {
            this.mapX = mapX;
            this.mapY = mapY;
            this.mapWidth = mapWidth;
            this.mapHeight = mapHeight;
            this.fadeHeight = fadeHeight;
            this.sideFadeWidth = sideFadeWidth;
        }

        static ClusterConfig defaults() {
            return new ClusterConfig(DEFAULT_MAP_X, DEFAULT_MAP_Y, DEFAULT_MAP_WIDTH, DEFAULT_MAP_HEIGHT,
                    DEFAULT_FADE_H, DEFAULT_SIDE_FADE_W);
        }

        /** Reads one 0/1 switch from np_style.cfg; any read problem gives the default. */
        static boolean flag(String key, boolean defaultValue) {
            File f = new File(PATH);
            if (!f.isFile()) return defaultValue;
            Properties p = new Properties();
            try {
                FileInputStream in = new FileInputStream(f);
                try {
                    p.load(in);
                } finally {
                    in.close();
                }
            } catch (Throwable t) {
                return defaultValue;
            }
            String v = p.getProperty(key);
            return v == null ? defaultValue : !"0".equals(v.trim());
        }

        static ClusterConfig load() {
            File f = new File(PATH);
            if (!f.isFile()) return defaults();
            Properties p = new Properties();
            try {
                FileInputStream in = new FileInputStream(f);
                try {
                    p.load(in);
                } finally {
                    in.close();
                }
            } catch (Throwable t) {
                ClusterLog.log("config read failed, using defaults: " + t);
                return defaults();
            }
            return fromProperties(p);
        }

        /** Parses and validates; any out-of-range value falls back to its default. */
        static ClusterConfig fromProperties(Properties p) {
            int x = clampOrDefault(p, "mapX", DEFAULT_MAP_X, 0, PAGE_WIDTH - 16);
            int y = clampOrDefault(p, "mapY", DEFAULT_MAP_Y, 0, PAGE_HEIGHT - 16);
            int w = clampOrDefault(p, "mapWidth", DEFAULT_MAP_WIDTH, 16, PAGE_WIDTH - x);
            int h = clampOrDefault(p, "mapHeight", DEFAULT_MAP_HEIGHT, 16, PAGE_HEIGHT - y);
            int fade = clampOrDefault(p, "fadeH", DEFAULT_FADE_H, 0, h / 2);
            int side = clampOrDefault(p, "sideFadeW", DEFAULT_SIDE_FADE_W, 0, w / 2);
            return new ClusterConfig(x, y, w, h, fade, side);
        }

        private static int clampOrDefault(Properties p, String key, int def, int min, int max) {
            String raw = p.getProperty(key);
            if (raw == null) return Math.min(Math.max(def, min), max);
            try {
                int v = Integer.parseInt(raw.trim());
                if (v >= min && v <= max) return v;
                ClusterLog.log("config " + key + "=" + v + " outside [" + min + "," + max + "], using default");
            } catch (NumberFormatException e) {
                ClusterLog.log("config " + key + " not an integer: " + raw);
            }
            return Math.min(Math.max(def, min), max);
        }

        @Override
        public String toString() {
            return mapWidth + "x" + mapHeight + "@" + mapX + "," + mapY + " fade=" + fadeHeight + "/" + sideFadeWidth;
        }
    }

    /** Whether a Type111 stream is currently being decoded onto Display 1. */
    static final class StreamState {
        private static volatile boolean active = false;

        private StreamState() {}

        static boolean isActive() {
            return active;
        }

        static void setActive(boolean value) {
            active = value;
        }
    }

    /**
     * Tracks the factory navigation page on Display 1 and hides its own content
     * only while a Type111 map is on screen. Unlike the Civic build (which always
     * replaced the compass with its Now Playing view), the Clarity build leaves the
     * factory page untouched whenever no stream is running.
     *
     * Clarity MainScreenControl IDs: 60/77 compass, 61/78 turn-by-turn.
     * All methods run on the main thread unless noted.
     */
    @SuppressWarnings("deprecation")
    static final class ClusterPage {
        private static final int[] NAV_SCREEN_IDS = {60, 61, 77, 78};
        private static final Handler MAIN = new Handler(Looper.getMainLooper());

        private static volatile AbsoluteLayout current = null;
        /** Containers whose children we hid, with each child's original visibility. */
        private static final Map<AbsoluteLayout, Map<View, Integer>> HIDDEN =
                new WeakHashMap<AbsoluteLayout, Map<View, Integer>>();

        private ClusterPage() {}

        static boolean isNavScreen(int screenId) {
            for (int id : NAV_SCREEN_IDS) {
                if (id == screenId) return true;
            }
            return false;
        }

        /** Any thread. */
        static AbsoluteLayout current() {
            return current;
        }

        /** Any thread. True while a navigation page is the visible cluster page. */
        static boolean isNavVisible() {
            AbsoluteLayout c = current;
            return c != null && c.isShown();
        }

        static void onNavScreenShown(AbsoluteLayout container) {
            current = container;
            if (StreamState.isActive()) hideChildren(container);
        }

        /** Any thread. Called when decoding starts (true) or stops (false). */
        static void onStreamActiveChanged(final boolean active) {
            MAIN.post(new Runnable() {
                @Override public void run() {
                    if (active) {
                        AbsoluteLayout c = current;
                        if (c != null) hideChildren(c);
                    } else {
                        restoreAll();
                    }
                }
            });
        }

        /** Main thread. Re-hides factory views re-shown or added during a stream. */
        static void keepHiddenWhileStreaming(AbsoluteLayout container) {
            if (StreamState.isActive()) hideChildren(container);
        }

        private static void hideChildren(AbsoluteLayout container) {
            Map<View, Integer> saved = HIDDEN.get(container);
            if (saved == null) {
                saved = new WeakHashMap<View, Integer>();
                HIDDEN.put(container, saved);
            }
            for (int i = 0; i < container.getChildCount(); i++) {
                View child = container.getChildAt(i);
                if (child == null) continue;
                if (!saved.containsKey(child)) saved.put(child, child.getVisibility());
                if (child.getVisibility() != View.INVISIBLE) child.setVisibility(View.INVISIBLE);
            }
        }

        private static void restoreAll() {
            List<AbsoluteLayout> containers = new ArrayList<AbsoluteLayout>(HIDDEN.keySet());
            for (AbsoluteLayout container : containers) {
                Map<View, Integer> saved = HIDDEN.get(container);
                if (saved == null) continue;
                for (Map.Entry<View, Integer> e : saved.entrySet()) {
                    // Only undo our own change; the factory may have changed it since.
                    if (e.getKey().getVisibility() == View.INVISIBLE) {
                        e.getKey().setVisibility(e.getValue());
                    }
                }
            }
            HIDDEN.clear();
            ClusterLog.log("restored factory navigation page content");
        }
    }

    /** SurfaceView whose Surface the decoder renders into; exposes a blocking wait. */
    static final class Cluster111View extends SurfaceView implements SurfaceHolder.Callback {
        private final Object lock = new Object();
        private volatile Surface surface = null;

        Cluster111View(Context displayContext) {
            super(displayContext);
            getHolder().addCallback(this);
        }

        Surface waitForSurface(long timeoutMs) throws InterruptedException {
            long end = System.currentTimeMillis() + timeoutMs;
            synchronized (lock) {
                while (surface == null) {
                    long remaining = end - System.currentTimeMillis();
                    if (remaining <= 0) break;
                    lock.wait(remaining);
                }
                return surface;
            }
        }

        boolean isSurfaceValid() {
            return surface != null;
        }

        @Override
        public void surfaceCreated(SurfaceHolder holder) {
            ClusterLog.log("surfaceCreated");
            synchronized (lock) {
                surface = holder.getSurface();
                lock.notifyAll();
            }
        }

        @Override
        public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {}

        @Override
        public void surfaceDestroyed(SurfaceHolder holder) {
            ClusterLog.log("surfaceDestroyed");
            synchronized (lock) {
                surface = null;
                lock.notifyAll();
            }
        }
    }

    /**
     * Transparent window drawn over the map that fades its edges into the black
     * cluster background (the non-music part of the Civic overlay layer).
     */
    static final class EdgeFadeView extends View {
        private static final int OPAQUE = 0xFF000000;
        private static final int CLEAR = 0x00000000;

        private final int fadeHeight;
        private final int sideFadeWidth;
        private final Paint top = new Paint();
        private final Paint bottom = new Paint();
        private final Paint left = new Paint();
        private final Paint right = new Paint();

        EdgeFadeView(Context displayContext, int fadeHeight, int sideFadeWidth) {
            super(displayContext);
            this.fadeHeight = fadeHeight;
            this.sideFadeWidth = sideFadeWidth;
        }

        @Override
        protected void onSizeChanged(int w, int h, int oldw, int oldh) {
            super.onSizeChanged(w, h, oldw, oldh);
            top.setShader(new LinearGradient(0, 0, 0, fadeHeight, OPAQUE, CLEAR, Shader.TileMode.CLAMP));
            bottom.setShader(new LinearGradient(0, h - fadeHeight, 0, h, CLEAR, OPAQUE, Shader.TileMode.CLAMP));
            left.setShader(new LinearGradient(0, 0, sideFadeWidth, 0, OPAQUE, CLEAR, Shader.TileMode.CLAMP));
            right.setShader(new LinearGradient(w - sideFadeWidth, 0, w, 0, CLEAR, OPAQUE, Shader.TileMode.CLAMP));
        }

        @Override
        protected void onDraw(Canvas canvas) {
            int w = getWidth();
            int h = getHeight();
            if (fadeHeight > 0) {
                canvas.drawRect(0, 0, w, fadeHeight, top);
                canvas.drawRect(0, h - fadeHeight, w, h, bottom);
            }
            if (sideFadeWidth > 0) {
                canvas.drawRect(0, 0, sideFadeWidth, h, left);
                canvas.drawRect(w - sideFadeWidth, 0, w, h, right);
            }
        }
    }

    /**
     * Owns the two Display 1 windows for one stream: the map SurfaceView
     * (TYPE_SYSTEM_OVERLAY) and the edge-fade layer above it (TYPE_SYSTEM_ERROR).
     * When the cluster leaves the navigation page both windows slide to x=-2000
     * instead of being removed, so the Surface and the decoder survive page flips.
     */
    @SuppressWarnings("deprecation")
    static final class ClusterWindows {
        private static final int OFFSCREEN_X = -2000;
        private static final long WATCH_INTERVAL_MS = 100L;
        private static final long MOUNT_TIMEOUT_MS = 2000L;
        private static final int DISPLAY_CLUSTER = 1;
        private static final int BASE_FLAGS = WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                | WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE
                | WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN
                | WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS;

        private final Handler main = new Handler(Looper.getMainLooper());
        private final ClusterConfig config;
        private final int[] pageOrigin = new int[2];
        private volatile boolean watching = false;
        private volatile boolean unmounted = false;
        private WindowManager wm;
        private Cluster111View mapView;
        private EdgeFadeView fadeView;
        private WindowManager.LayoutParams mapLp;
        private WindowManager.LayoutParams fadeLp;

        ClusterWindows(ClusterConfig config) {
            this.config = config;
        }

        /** Called off the main thread; blocks until the windows exist or the timeout passes. */
        Cluster111View mount(final AbsoluteLayout page) throws InterruptedException {
            final Object ready = new Object();
            final boolean[] done = {false};
            main.post(new Runnable() {
                @Override public void run() {
                    try {
                        addWindows(page);
                    } catch (Throwable t) {
                        ClusterLog.log("window add failed: " + t);
                        removeWindows();
                    }
                    synchronized (ready) {
                        done[0] = true;
                        ready.notifyAll();
                    }
                }
            });
            long end = System.currentTimeMillis() + MOUNT_TIMEOUT_MS;
            synchronized (ready) {
                while (!done[0]) {
                    long remaining = end - System.currentTimeMillis();
                    if (remaining <= 0) break;
                    ready.wait(remaining);
                }
            }
            return mapView;
        }

        private void addWindows(AbsoluteLayout page) {
            if (unmounted) return;
            Context pageCtx = page.getContext();
            DisplayManager dm = (DisplayManager) pageCtx.getSystemService(Context.DISPLAY_SERVICE);
            Display cluster = dm.getDisplay(DISPLAY_CLUSTER);
            Context ctx = (cluster != null) ? pageCtx.createDisplayContext(cluster) : pageCtx;
            wm = (WindowManager) ctx.getSystemService(Context.WINDOW_SERVICE);

            boolean shown = page.isShown();
            page.getLocationOnScreen(pageOrigin);

            mapView = new Cluster111View(ctx);
            mapLp = layoutParams(WindowManager.LayoutParams.TYPE_SYSTEM_OVERLAY, shown);
            wm.addView(mapView, mapLp);

            if (config.fadeHeight > 0 || config.sideFadeWidth > 0) {
                fadeView = new EdgeFadeView(ctx, config.fadeHeight, config.sideFadeWidth);
                fadeLp = layoutParams(WindowManager.LayoutParams.TYPE_SYSTEM_ERROR, shown);
                wm.addView(fadeView, fadeLp);
            }
            ClusterLog.log("mounted map window " + config + " pageOrigin="
                    + pageOrigin[0] + "," + pageOrigin[1] + " shown=" + shown);
            startVisibilityWatch(shown);
        }

        private WindowManager.LayoutParams layoutParams(int type, boolean shown) {
            WindowManager.LayoutParams lp = new WindowManager.LayoutParams(
                    config.mapWidth, config.mapHeight,
                    shown ? pageOrigin[0] + config.mapX : OFFSCREEN_X,
                    pageOrigin[1] + config.mapY,
                    type, BASE_FLAGS, PixelFormat.TRANSLUCENT);
            lp.gravity = Gravity.TOP | Gravity.LEFT;
            return lp;
        }

        private void startVisibilityWatch(final boolean initiallyShown) {
            if (unmounted) return;
            watching = true;
            main.post(new Runnable() {
                private boolean lastShown = initiallyShown;

                @Override public void run() {
                    if (!watching || unmounted) return;
                    AbsoluteLayout page = ClusterPage.current();
                    boolean nowShown = page != null && page.isShown();
                    if (nowShown) ClusterPage.keepHiddenWhileStreaming(page);
                    if (nowShown != lastShown) {
                        lastShown = nowShown;
                        if (nowShown) page.getLocationOnScreen(pageOrigin);
                        move(nowShown);
                    }
                    main.postDelayed(this, WATCH_INTERVAL_MS);
                }
            });
        }

        private void move(boolean shown) {
            int x = shown ? pageOrigin[0] + config.mapX : OFFSCREEN_X;
            int y = pageOrigin[1] + config.mapY;
            reposition(mapView, mapLp, x, y);
            reposition(fadeView, fadeLp, x, y);
        }

        private void reposition(View v, WindowManager.LayoutParams lp, int x, int y) {
            if (v == null || lp == null) return;
            lp.x = x;
            lp.y = y;
            try {
                wm.updateViewLayout(v, lp);
            } catch (Throwable t) {
                ClusterLog.log("updateViewLayout failed: " + t);
            }
        }

        /** Any thread. */
        void unmount() {
            unmounted = true;
            watching = false;
            main.post(new Runnable() {
                @Override public void run() {
                    removeWindows();
                }
            });
        }

        private void removeWindows() {
            removeQuietly(fadeView);
            removeQuietly(mapView);
            fadeView = null;
            mapView = null;
            ClusterLog.log("removed map windows");
        }

        private void removeQuietly(View v) {
            if (v == null || wm == null) return;
            try {
                wm.removeView(v);
            } catch (Throwable t) {
                ClusterLog.log("removeView failed: " + t);
            }
        }
    }

    /**
     * One frame from @cp_s111: [u32 big-endian length][u8 isConfig][Annex-B NAL unit(s)].
     * Media packets share one growing buffer owned by the reader thread (valid until the next
     * read) so steady 30 fps streaming allocates nothing and avoids Dalvik GC pauses; config
     * packets get their own copy because the session keeps them.
     */
    static final class StreamPacket {
        static final int MAX_LENGTH = 1024 * 1024;
        private static final int NAL_TYPE_MASK = 0x1f;
        private static final int START_CODE_LENGTH = 4;
        static final int NAL_IDR = 5;
        static final int NAL_SPS = 7;
        static final int NAL_PPS = 8;

        private static final int INITIAL_BUFFER = 64 * 1024;
        private static byte[] shared = new byte[INITIAL_BUFFER];

        /** Packet flags from the hook: media, codec config, or catch-up replay since the last IDR. */
        static final int FLAG_CONFIG = 1;
        static final int FLAG_REPLAY = 2;

        final boolean isConfig;
        final boolean isReplay;
        final byte[] data;
        final int length;

        private StreamPacket(boolean isConfig, byte[] data, int length, boolean isReplay) {
            this.isConfig = isConfig;
            this.isReplay = isReplay;
            this.data = data;
            this.length = length;
        }

        /** Called only from the single stream reader thread. */
        static StreamPacket read(DataInputStream in) throws IOException {
            int len = in.readInt();
            int flags = in.readUnsignedByte();
            if (len <= 0 || len > MAX_LENGTH) throw new IOException("bad packet length " + len);
            if (flags == FLAG_CONFIG) {
                byte[] config = new byte[len];
                in.readFully(config);
                return new StreamPacket(true, config, len, false);
            }
            if (shared.length < len) shared = new byte[Math.max(len, shared.length * 2)];
            in.readFully(shared, 0, len);
            return new StreamPacket(false, shared, len, flags == FLAG_REPLAY);
        }

        /** NAL type of the first unit after its 4-byte start code, or 0 if too short. */
        int nalType() {
            return length > START_CODE_LENGTH ? (data[START_CODE_LENGTH] & NAL_TYPE_MASK) : 0;
        }
    }

    /**
     * Hardware H.264 decoder (Tegra MediaCodec, API 17 buffer-array API) rendering
     * straight to the map Surface. Input waits for the first IDR so the cluster
     * never shows P-frame macroblock corruption on start-up.
     */
    static final class AvcDecoder {
        interface FirstFrameListener {
            void onFirstFrame();
        }

        private static final String MIME = "video/avc";
        private static final long FRAME_INTERVAL_US = 16667L;
        private static final long INPUT_TIMEOUT_US = 25000L;
        private static final int INPUT_RETRIES = 20;
        private static final long OUTPUT_TIMEOUT_US = 20000L;
        private static final long DRAIN_JOIN_MS = 300L;
        private static final int LOG_EVERY_FRAMES = 300;

        private final MediaCodec codec;
        private final ByteBuffer[] inputBuffers;
        private final Cluster111View view;
        private final Thread drainThread;
        private volatile boolean running = true;
        private boolean seenIdr = false;
        private long ptsUs = 0;
        /** Highest timestamp of a catch-up frame: those are decoded for reference but not drawn. */
        private volatile long lastReplayPtsUs = -1;
        /** False while a camera or handover is under way: frames are still decoded but not drawn. */
        private volatile boolean drawing = true;

        boolean isDrawing() {
            return drawing;
        }

        void setDrawing(boolean value) {
            drawing = value;
        }

        AvcDecoder(byte[] spsPps, int width, int height, Surface surface, Cluster111View view,
                   final FirstFrameListener listener) {
            this.view = view;
            MediaFormat fmt = MediaFormat.createVideoFormat(MIME, width, height);
            fmt.setByteBuffer("csd-0", ByteBuffer.wrap(spsPps));
            codec = MediaCodec.createDecoderByType(MIME);
            try {
                codec.configure(fmt, surface, null, 0);
                codec.start();
                inputBuffers = codec.getInputBuffers();
            } catch (RuntimeException e) {
                // Free the hardware decoder slot; the poller retries every 500 ms.
                codec.release();
                throw e;
            }
            drainThread = new Thread(new Runnable() {
                @Override public void run() {
                    drain(listener);
                }
            }, "Cluster111Drain");
            drainThread.start();
        }

        /** Queues one Annex-B unit; returns false if the decoder can no longer accept input. */
        boolean feed(StreamPacket packet) {
            int nal = packet.nalType();
            if (nal == StreamPacket.NAL_IDR) {
                seenIdr = true;
            } else if (!seenIdr && nal != StreamPacket.NAL_SPS && nal != StreamPacket.NAL_PPS) {
                return true;
            }
            int idx = -1;
            for (int tries = 0; tries < INPUT_RETRIES && running && view.isSurfaceValid(); tries++) {
                idx = codec.dequeueInputBuffer(INPUT_TIMEOUT_US);
                if (idx >= 0) break;
            }
            if (idx < 0) return running && view.isSurfaceValid();
            ByteBuffer buf = inputBuffers[idx];
            if (packet.length > buf.capacity()) {
                ClusterLog.log("dropping NAL larger than input buffer: " + packet.length);
                codec.queueInputBuffer(idx, 0, 0, ptsUs, 0);
                return true;
            }
            buf.clear();
            buf.put(packet.data, 0, packet.length);
            ptsUs += FRAME_INTERVAL_US;
            if (packet.isReplay) lastReplayPtsUs = ptsUs;
            int flags = (nal == StreamPacket.NAL_IDR) ? MediaCodec.BUFFER_FLAG_SYNC_FRAME : 0;
            codec.queueInputBuffer(idx, 0, packet.length, ptsUs, flags);
            return true;
        }

        private void drain(FirstFrameListener listener) {
            MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();
            FrameTiming window = new FrameTiming();
            FrameTiming session = new FrameTiming();
            int rendered = 0;
            int skipped = 0;
            while (running && view.isSurfaceValid()) {
                try {
                    int idx = codec.dequeueOutputBuffer(info, OUTPUT_TIMEOUT_US);
                    while (idx >= 0) {
                        if (!drawing || info.presentationTimeUs <= lastReplayPtsUs) {
                            codec.releaseOutputBuffer(idx, false);
                            skipped++;
                            idx = codec.dequeueOutputBuffer(info, 0);
                            continue;
                        }
                        codec.releaseOutputBuffer(idx, true);
                        long now = System.nanoTime();
                        window.onFrame(now);
                        session.onFrame(now);
                        rendered++;
                        if (rendered == 1) listener.onFirstFrame();
                        if (rendered == 1) {
                            ClusterLog.log("Display 1 rendered frame #1; catch-up frames decoded, not drawn: " + skipped);
                        } else if (rendered % LOG_EVERY_FRAMES == 0) {
                            ClusterLog.log("Display 1 rendered frame #" + rendered + "; last "
                                    + LOG_EVERY_FRAMES + ": " + window.summary() + "; " + SystemStats.snapshot());
                            window.resetKeepingLast();
                        }
                        idx = codec.dequeueOutputBuffer(info, 0);
                    }
                } catch (Throwable t) {
                    ClusterLog.log("drain stopped: " + t);
                    break;
                }
            }
            ClusterLog.log("decoder timing for session: frames=" + rendered + "; " + session.summary());
        }

        void release() {
            running = false;
            try {
                drainThread.join(DRAIN_JOIN_MS);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            }
            try {
                codec.stop();
            } catch (Throwable t) {
                ClusterLog.log("codec stop: " + t);
            }
            try {
                codec.release();
            } catch (Throwable t) {
                ClusterLog.log("codec release: " + t);
            }
        }
    }

    /**
     * Hides the factory voice-command screen that the cluster shows while CarPlay
     * Siri is listening (Siri's own orb stays on the center screen).
     *
     * Factory path (ContentsVoicePortal.onRecognizeStateChangeForCarPlay, caller 3):
     * states 2/3 set voice flag 4 and request cluster interrupt screen 68; state 1
     * clears flag 4 with an XOR and closes the screen. Because of the XOR, a whole
     * Siri session is either skipped or passed through, never half of it. Honda's
     * own voice commands use a different path and are untouched.
     *
     * Toggle: suppressSiriPrompt=0 in /data/local/tmp/np_style.cfg restores the
     * factory behaviour from the next Siri session.
     */
    static final class SiriPromptSuppressor {
        private static final String VOICE_PORTAL = DISPLAY_PACKAGE + ".contents.vr.ContentsVoicePortal";
        private static final int STATE_ENDED = 1;
        private static final int STATE_LISTENING = 2;
        private static final int STATE_RECOGNIZING = 3;
        /* Decision for the current Siri session; null when no session is open. */
        private static Boolean sessionSuppressed = null;

        private SiriPromptSuppressor() {}

        static void install(ClassLoader loader) {
            try {
                Class<?> cls = loader.loadClass(VOICE_PORTAL);
                Method m = cls.getDeclaredMethod("onRecognizeStateChangeForCarPlay", android.os.Message.class);
                XposedBridge.hookMethod(m, new XC_MethodHook() {
                    @Override
                    protected void beforeHookedMethod(MethodHookParam param) {
                        Object arg = param.args[0];
                        if (!(arg instanceof android.os.Message)) return;
                        Object obj = ((android.os.Message) arg).obj;
                        if (!(obj instanceof Integer)) return;
                        if (shouldSkip((Integer) obj)) param.setResult(Integer.valueOf(0));
                    }
                });
                ClusterLog.log("hooked CarPlay Siri cluster prompt (suppress=" + enabledInConfig() + ")");
            } catch (Throwable t) {
                ClusterLog.log("Siri prompt hook not installed: " + t);
            }
        }

        static synchronized boolean shouldSkip(int state) {
            if (state == STATE_LISTENING || state == STATE_RECOGNIZING) {
                if (sessionSuppressed == null) {
                    sessionSuppressed = Boolean.valueOf(enabledInConfig());
                    ClusterLog.log("CarPlay Siri started; factory cluster prompt "
                            + (sessionSuppressed ? "hidden" : "shown"));
                }
                return sessionSuppressed;
            }
            if (state == STATE_ENDED) {
                boolean skip = sessionSuppressed != null && sessionSuppressed;
                sessionSuppressed = null;
                return skip;
            }
            return false; // invalid state: the factory method only logs and returns
        }

        private static boolean enabledInConfig() {
            return ClusterConfig.flag("suppressSiriPrompt", true);
        }
    }

    /**
     * Gives the factory camera views priority over the cluster map (issue #234).
     *
     * Two thin reporters run in factory processes and never throw into them:
     *  - camera app: Activity.performResume (after) = camera shown, performPause (before) = closing;
     *  - CarPlay app: performPause (before) = the center screen is starting a handover, which is
     *    where the 2026-12-18 capture showed ~3 s pause timeouts while the map was running.
     * Reports are sent from a background thread so the factory lifecycle call is not delayed.
     * In externaldisplay the stream client ends its session (releasing the second decoder and
     * the overlay, restoring the factory page) while a camera is shown or for HANDOVER_HOLD_MS
     * after a CarPlay handover starts, and reconnects RESUME_DELAY_MS after the last camera view
     * closes. Disable the handover pause with pauseOnCarPlayHandover=0 in np_style.cfg. Any app
     * could send this broadcast; the worst it can do is hide the map.
     */
    static final class CameraGuard {
        static final String CAMERA_PACKAGE = "com.mitsubishielectric.ada.app.camera";
        static final String CARPLAY_PACKAGE = "com.mitsubishielectric.ada.app.carplay";
        private static final String ACTION = "dev.autohack.cluster111.CAMERA_STATE";
        private static final String EXTRA_SOURCE = "source";
        private static final String EXTRA_PHASE = "phase";
        private static final String EXTRA_SCREEN = "screen";
        private static final String PHASE_RESUMED = "resumed";
        private static final String PHASE_PAUSING = "pausing";
        private static final long RESUME_DELAY_MS = 2000L;
        private static final long HANDOVER_HOLD_MS = 4000L;

        private static volatile boolean cameraShown = false;
        private static volatile long cameraChangedAtMs = 0L;
        private static volatile long handoverUntilMs = 0L;
        private static volatile boolean pauseOnHandover = true;
        /** cameraPauseMode=release ends the session (frees the decoder); default freeze keeps decoding, stops drawing. */
        private static volatile boolean releaseDecoder = false;
        private static boolean reporterInstalled = false;
        private static android.os.Handler sender;

        private CameraGuard() {}

        /** Camera or CarPlay app process. */
        static synchronized void installReporter(String pkg) {
            if (reporterInstalled) return;
            reporterInstalled = true;
            try {
                android.os.HandlerThread t = new android.os.HandlerThread("Cluster111Report");
                t.start();
                sender = new android.os.Handler(t.getLooper());
                hookLifecycle(pkg, "performResume", false, PHASE_RESUMED);
                hookLifecycle(pkg, "performPause", true, PHASE_PAUSING);
            } catch (Throwable ignored) {
                // Without the reporter the map simply keeps running; the factory app is untouched.
            }
        }

        private static void hookLifecycle(final String pkg, String method, final boolean before,
                                          final String phase) throws NoSuchMethodException {
            Method m = Activity.class.getDeclaredMethod(method);
            XposedBridge.hookMethod(m, new XC_MethodHook() {
                @Override
                protected void beforeHookedMethod(MethodHookParam hook) {
                    if (before) report(pkg, phase, hook.thisObject);
                }

                @Override
                protected void afterHookedMethod(MethodHookParam hook) {
                    if (!before) report(pkg, phase, hook.thisObject);
                }
            });
        }

        private static void report(final String pkg, final String phase, Object activity) {
            try {
                final Activity a = (Activity) activity;
                final String screen = a.getClass().getSimpleName();
                final Context app = a.getApplicationContext();
                sender.post(new Runnable() {
                    @Override public void run() {
                        try {
                            Intent intent = new Intent(ACTION);
                            intent.setPackage(DISPLAY_PACKAGE);
                            intent.putExtra(EXTRA_SOURCE, pkg);
                            intent.putExtra(EXTRA_PHASE, phase);
                            intent.putExtra(EXTRA_SCREEN, screen);
                            app.sendBroadcast(intent);
                        } catch (Throwable ignored) {
                            // Never disturb the factory app.
                        }
                    }
                });
            } catch (Throwable ignored) {
                // Never disturb the factory app.
            }
        }

        /** externaldisplay process. */
        static void listen(Context context) {
            pauseOnHandover = ClusterConfig.flag("pauseOnCarPlayHandover", true);
            releaseDecoder = !ClusterConfig.flag("cameraFreezeMap", true);
            try {
                context.registerReceiver(new BroadcastReceiver() {
                    @Override public void onReceive(Context c, Intent intent) {
                        update(intent.getStringExtra(EXTRA_SOURCE), intent.getStringExtra(EXTRA_PHASE),
                                intent.getStringExtra(EXTRA_SCREEN));
                    }
                }, new IntentFilter(ACTION));
                ClusterLog.log("camera guard listening; pauseOnCarPlayHandover=" + pauseOnHandover
                        + "; cameraFreezeMap=" + !releaseDecoder);
            } catch (Throwable t) {
                ClusterLog.log("camera guard unavailable: " + t);
            }
        }

        private static void update(String source, String phase, String screen) {
            long now = System.currentTimeMillis();
            boolean resumed = PHASE_RESUMED.equals(phase);
            if (CAMERA_PACKAGE.equals(source)) {
                cameraShown = resumed;
                cameraChangedAtMs = now;
                ClusterLog.log("camera " + (resumed ? "shown" : "closing") + ": " + screen
                        + "; map streaming=" + StreamState.isActive() + "; " + SystemStats.snapshot());
            } else if (CARPLAY_PACKAGE.equals(source)) {
                handoverUntilMs = (!resumed && pauseOnHandover) ? now + HANDOVER_HOLD_MS : 0L;
                ClusterLog.log("carplay screen " + phase + ": " + screen + "; map streaming="
                        + StreamState.isActive() + (handoverUntilMs > 0 ? "; holding map" : ""));
            }
        }

        /** Any thread. True while the map must not run: a camera is shown or a handover is under way. */
        static boolean isActive() {
            return cameraShown || System.currentTimeMillis() < handoverUntilMs;
        }

        /** Any thread. True when a camera or handover should end the session instead of freezing the map. */
        static boolean releasesDecoder() {
            return releaseDecoder;
        }

        /** Any thread. Also true for RESUME_DELAY_MS after the last camera view closed. */
        static boolean mapBlocked() {
            return isActive() || System.currentTimeMillis() - cameraChangedAtMs < RESUME_DELAY_MS;
        }
    }

    /**
     * One-line memory and load summary for the logs (issue #234): MemFree/LowFree/Cached/
     * SwapFree from /proc/meminfo, the 1-minute load average and this process's RSS, all in kB.
     * Reads three small proc files; called at most every 300 frames and on state changes.
     */
    static final class SystemStats {
        private static final String[] MEMINFO_KEYS = {"MemFree:", "LowFree:", "Cached:", "SwapFree:"};

        private SystemStats() {}

        static String snapshot() {
            StringBuilder out = new StringBuilder("sys");
            try {
                for (String line : readLines("/proc/meminfo", 20)) {
                    for (String key : MEMINFO_KEYS) {
                        if (line.startsWith(key)) out.append(' ').append(key).append(firstNumber(line));
                    }
                }
                List<String> load = readLines("/proc/loadavg", 1);
                if (!load.isEmpty()) out.append(" load1=").append(load.get(0).split(" ")[0]);
                for (String line : readLines("/proc/self/status", 30)) {
                    if (line.startsWith("VmRSS:")) out.append(" rss=").append(firstNumber(line));
                }
            } catch (Throwable t) {
                out.append(" unavailable");
            }
            return out.toString();
        }

        private static List<String> readLines(String path, int max) throws IOException {
            List<String> lines = new ArrayList<String>();
            BufferedReader r = new BufferedReader(new FileReader(path), 1024);
            try {
                String line;
                while (lines.size() < max && (line = r.readLine()) != null) lines.add(line);
            } finally {
                r.close();
            }
            return lines;
        }

        private static String firstNumber(String line) {
            String[] parts = line.trim().split("\\s+");
            return parts.length > 1 ? parts[1] : "?";
        }
    }

    /**
     * Gaps between consecutive rendered frames. At 30 fps frames are ~33 ms apart;
     * a gap over 50 ms is a visible hitch and over 100 ms a stall.
     */
    static final class FrameTiming {
        private static final long NS_PER_MS = 1000000L;
        private static final long LATE_NS = 50L * NS_PER_MS;
        private static final long STALL_NS = 100L * NS_PER_MS;

        private long firstNs = 0;
        private long lastNs = 0;
        private long maxGapNs = 0;
        private int frames = 0;
        private int late = 0;
        private int stalls = 0;

        void onFrame(long nowNs) {
            if (lastNs != 0) {
                long gap = nowNs - lastNs;
                if (gap > maxGapNs) maxGapNs = gap;
                if (gap > LATE_NS) late++;
                if (gap > STALL_NS) stalls++;
            } else {
                firstNs = nowNs;
            }
            lastNs = nowNs;
            frames++;
        }

        /** Starts a new window that measures its first gap from the previous frame. */
        void resetKeepingLast() {
            firstNs = lastNs;
            maxGapNs = 0;
            frames = 1;
            late = 0;
            stalls = 0;
        }

        String summary() {
            long spanNs = lastNs - firstNs;
            String fps = (frames > 1 && spanNs > 0)
                    ? String.format(java.util.Locale.US, "%.1f", (frames - 1) * 1e9 / spanNs) : "n/a";
            return "fps=" + fps + " maxGapMs=" + (maxGapNs / NS_PER_MS) + " gaps>50ms=" + late
                    + " gaps>100ms=" + stalls;
        }
    }

    /**
     * Background loop that connects to the jmcs hook's @cp_s111 socket, mounts the
     * Display 1 windows and decodes the Type111 stream. Each disconnect tears
     * everything down and restores the factory page; the loop then reconnects.
     */
    @SuppressWarnings("deprecation")
    static final class StreamClient implements Runnable {
        private static final String SOCKET_NAME = "cp_s111";
        private static final long IDLE_POLL_MS = 500L;
        private static final long RETRY_DELAY_MS = 500L;
        /* No stream source yet: back off so the log and the CPU stay quiet. */
        private static final long MAX_WAIT_DELAY_MS = 2000L;
        private static final long HEARTBEAT_MS = 60000L;

        private long waitDelayMs = RETRY_DELAY_MS;
        private boolean waitingLogged = false;
        private static final long SURFACE_TIMEOUT_MS = 3000L;
        /** About 1-2 s of map video; sized for the unit's ~35 MB of free low memory (issue #234). */
        private static final int SOCKET_RECEIVE_BUFFER = 256 * 1024;
        private static final int SOCKET_READ_BUFFER = 64 * 1024;

        private static boolean started = false;

        private StreamClient() {}

        static synchronized void startOnce() {
            if (started) return;
            started = true;
            new Thread(new StreamClient(), "Cluster111Poller").start();
        }

        @Override
        public void run() {
            ClusterLog.log("poller thread started");
            try {
                loop();
            } finally {
                // Should never happen; if it does, the log says so instead of going silent.
                ClusterLog.log("poller thread exiting");
            }
        }

        private void loop() {
            long attempts = 0;
            long lastHeartbeat = System.currentTimeMillis();
            while (!Thread.currentThread().isInterrupted()) {
                try {
                    if (ClusterPage.current() == null || CameraGuard.mapBlocked()) {
                        Thread.sleep(IDLE_POLL_MS);
                        continue;
                    }
                    attempts++;
                    if (runOneSession()) {
                        waitDelayMs = RETRY_DELAY_MS;
                        waitingLogged = false;
                        Thread.sleep(RETRY_DELAY_MS);
                    } else {
                        Thread.sleep(waitDelayMs);
                        waitDelayMs = Math.min(waitDelayMs * 2, MAX_WAIT_DELAY_MS);
                    }
                    long now = System.currentTimeMillis();
                    if (now - lastHeartbeat >= HEARTBEAT_MS) {
                        lastHeartbeat = now;
                        ClusterLog.log("poller alive; connect attempts=" + attempts);
                    }
                } catch (InterruptedException e) {
                    ClusterLog.log("poller interrupted");
                    return;
                } catch (Throwable t) {
                    // A factory crash handler may swallow uncaught errors and let this
                    // thread die silently, so catch everything, report it and keep polling.
                    ClusterLog.log("poller error (continuing): " + t);
                    try {
                        Thread.sleep(MAX_WAIT_DELAY_MS);
                    } catch (InterruptedException e) {
                        return;
                    }
                }
            }
        }

        /** Returns false if no stream source was listening (nothing to tear down). */
        private boolean runOneSession() throws InterruptedException {
            LocalSocket socket = new LocalSocket();
            try {
                socket.connect(new LocalSocketAddress(SOCKET_NAME, LocalSocketAddress.Namespace.ABSTRACT));
            } catch (java.io.IOException e) {
                if (!waitingLogged) {
                    waitingLogged = true;
                    ClusterLog.log("no stream source on @" + SOCKET_NAME + " yet; waiting (" + e.getMessage() + ")");
                }
                closeQuietly(socket);
                return false;
            }
            ClusterWindows windows = null;
            AvcDecoder decoder = null;
            try {
                ClusterLog.log("connected to @" + SOCKET_NAME);
                socket.setReceiveBufferSize(SOCKET_RECEIVE_BUFFER);
                DataInputStream in = new DataInputStream(
                        new BufferedInputStream(socket.getInputStream(), SOCKET_READ_BUFFER));
                byte[] spsPps = awaitConfig(in);
                if (CameraGuard.isActive()) {
                    ClusterLog.log("camera or handover before decoder start; session skipped");
                    return true;
                }

                AbsoluteLayout page = ClusterPage.current();
                if (page == null) throw new IllegalStateException("navigation page gone");
                ClusterConfig config = ClusterConfig.load();
                windows = new ClusterWindows(config);
                Cluster111View view = windows.mount(page);
                if (view == null) throw new IllegalStateException("map window not mounted");
                Surface surface = view.waitForSurface(SURFACE_TIMEOUT_MS);
                if (surface == null) throw new IllegalStateException("surface timeout");

                decoder = new AvcDecoder(spsPps, config.mapWidth, config.mapHeight, surface, view,
                        new AvcDecoder.FirstFrameListener() {
                            @Override public void onFirstFrame() {
                                StreamState.setActive(true);
                                ClusterPage.onStreamActiveChanged(true);
                            }
                        });
                ClusterLog.log("decoder started " + config + "; " + SystemStats.snapshot());
                pump(in, decoder, view, spsPps);
            } catch (InterruptedException e) {
                throw e;
            } catch (Throwable t) {
                // EOF here is the normal end of a CarPlay session.
                ClusterLog.log("session ended: " + t.getClass().getSimpleName() + ": " + t.getMessage()
                        + "; " + SystemStats.snapshot());
            } finally {
                if (decoder != null) decoder.release();
                if (StreamState.isActive()) {
                    StreamState.setActive(false);
                    ClusterPage.onStreamActiveChanged(false);
                }
                if (windows != null) windows.unmount();
                closeQuietly(socket);
            }
            return true;
        }

        private static void closeQuietly(LocalSocket socket) {
            try {
                socket.close();
            } catch (Throwable ignored) {
                // Already closed by the peer.
            }
        }

        private static byte[] awaitConfig(DataInputStream in) throws java.io.IOException {
            while (true) {
                StreamPacket p = StreamPacket.read(in);
                if (p.isConfig) return p.data;
            }
        }

        private static void pump(DataInputStream in, AvcDecoder decoder, Cluster111View view, byte[] spsPps)
                throws java.io.IOException {
            while (view.isSurfaceValid()) {
                StreamPacket p = StreamPacket.read(in);
                if (p.isConfig) {
                    if (Arrays.equals(p.data, spsPps)) continue;
                    ClusterLog.log("stream reconfigured; restarting decoder");
                    return;
                }
                if (CameraGuard.isActive() && CameraGuard.releasesDecoder()) {
                    ClusterLog.log("camera or handover; pausing cluster map and releasing decoder");
                    return;
                }
                boolean draw = !CameraGuard.mapBlocked();
                if (draw != decoder.isDrawing()) {
                    decoder.setDrawing(draw);
                    ClusterLog.log(draw ? "camera clear; drawing the map again"
                                        : "camera or handover; map frozen, decoding continues; " + SystemStats.snapshot());
                }
                if (!decoder.feed(p)) return;
            }
        }
    }
}
