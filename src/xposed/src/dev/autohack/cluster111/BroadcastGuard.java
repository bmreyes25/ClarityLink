package dev.autohack.cluster111;

import android.content.Context;
import android.os.RemoteCallbackList;
import android.os.SystemClock;
import android.util.Log;

import de.robv.android.xposed.XC_MethodHook;
import de.robv.android.xposed.XposedBridge;

import java.io.File;
import java.io.FileWriter;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.Map;
import java.util.WeakHashMap;

/**
 * Keeps the factory services from wedging their listener lists.
 *
 * The Mitsubishi services write every broadcast as
 *   n = list.beginBroadcast(); for (...) item.onX(...); list.finishBroadcast();
 * inside a try that catches RemoteException but has no finally. When a listener dies or throws
 * during the loop, finishBroadcast() is skipped and the list stays "in a broadcast" for good.
 * Every later beginBroadcast() then throws IllegalStateException. On a Java thread that kills
 * the service; on a native callback thread the exception is left pending and Dalvik aborts at
 * the next class lookup. Seen in:
 *   mcservice (media service): onStrageEvent, onPositionUpdate, modes and audio-format callbacks;
 *     after two deaths Android stops restarting it and CarPlay reports no device.
 *   carplayapservice: PhoneControl.notifyCarPlayPhoneInfoCallback and setCarPlayAppStatus; the
 *     CarPlay app crashed five times in a row on the remote exception (2026-12-20).
 *   navigation apservice: NavigationNaviInfoProvider.updateTimeZone at HMI start, so the time
 *     zone was not applied (wrong clock right after start-up).
 *
 * In those processes only, before beginBroadcast() the guard checks whether a previous broadcast
 * was never finished, the exact condition that would throw, and closes it. To tell a leak from a
 * broadcast another thread is still running, it remembers which thread began each broadcast:
 *   owner gone, finished, or the current thread  -> leaked: close it now
 *   owner another live thread                   -> wait up to OWNER_WAIT_MS for it to finish,
 *                                                  then close it (stock code would have thrown)
 */
final class BroadcastGuard {
    static final String MCSERVICE_PACKAGE = "com.mitsubishielectric.ada.framework.mcservice";
    static final String CARPLAY_SERVICE_PACKAGE = "com.mitsubishielectric.ada.appservice.carplayapservice";
    static final String NAVIGATION_SERVICE_PACKAGE = "com.mitsubishielectric.ada.appservice.navigation";
    private static final String TAG = "ClarityLink";
    /** In the service's files dir; logcat rotates within minutes here (CarPlay GPS lines). */
    private static final String LOG_NAME = "claritylink_guard.log";
    private static final long LOG_MAX_BYTES = 8192L;
    private static final long OWNER_WAIT_MS = 200L;
    private static final long OWNER_POLL_MS = 10L;

    private static boolean installed = false;
    private static Field broadcastCount;
    private static File logFile;
    private static String label = "service";
    /** List -> thread that began its current broadcast. Weak keys: lists are never kept alive. */
    private static final Map<Object, Thread> owners = new WeakHashMap<Object, Thread>();

    private BroadcastGuard() {}

    static boolean guards(String pkg) {
        return MCSERVICE_PACKAGE.equals(pkg) || CARPLAY_SERVICE_PACKAGE.equals(pkg)
                || NAVIGATION_SERVICE_PACKAGE.equals(pkg);
    }

    static synchronized void install(Context context, String pkg) {
        if (installed) return;
        installed = true;
        label = pkg.substring(pkg.lastIndexOf('.') + 1);
        try {
            logFile = new File(context.getFilesDir(), LOG_NAME);
            broadcastCount = RemoteCallbackList.class.getDeclaredField("mBroadcastCount");
            broadcastCount.setAccessible(true);
            Method begin = RemoteCallbackList.class.getDeclaredMethod("beginBroadcast");
            Method finish = RemoteCallbackList.class.getDeclaredMethod("finishBroadcast");
            XposedBridge.hookMethod(begin, new XC_MethodHook() {
                @Override
                protected void beforeHookedMethod(MethodHookParam hook) {
                    closeLeakedBroadcast((RemoteCallbackList<?>) hook.thisObject);
                    // Owner recorded before the real call: a thread arriving right after it
                    // starts sees a live owner and waits, instead of closing a fresh broadcast.
                    synchronized (owners) {
                        owners.put(hook.thisObject, Thread.currentThread());
                    }
                }

                @Override
                protected void afterHookedMethod(MethodHookParam hook) {
                    if (!hook.hasThrowable()) return;
                    synchronized (owners) {
                        if (owners.get(hook.thisObject) == Thread.currentThread()) owners.remove(hook.thisObject);
                    }
                }
            });
            XposedBridge.hookMethod(finish, new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam hook) {
                    synchronized (owners) {
                        owners.remove(hook.thisObject);
                    }
                }
            });
            record("guard installed");
        } catch (Throwable t) {
            // Without the guard the service runs exactly as shipped.
            record("guard not installed: " + t);
        }
    }

    private static void closeLeakedBroadcast(RemoteCallbackList<?> list) {
        try {
            // RemoteCallbackList throws exactly when mBroadcastCount > 0 at beginBroadcast().
            if (broadcastCount.getInt(list) <= 0) return;
            Thread owner;
            synchronized (owners) {
                owner = owners.get(list);
            }
            Thread self = Thread.currentThread();
            boolean otherLive = owner != null && owner != self && owner.isAlive();
            if (otherLive && finishesWithin(list, OWNER_WAIT_MS)) return;
            int open = broadcastCount.getInt(list);
            if (open <= 0) return;
            list.finishBroadcast();
            record("closed a broadcast left open by a listener failure (" + open + " listeners, "
                    + self.getName() + (otherLive ? ", owner " + owner.getName() + " still alive" : "")
                    + ")");
        } catch (Throwable t) {
            // Leave the factory path untouched; it behaves as stock.
            record("guard skipped: " + t);
        }
    }

    /** True if the other thread's broadcast finishes within waitMs. */
    private static boolean finishesWithin(RemoteCallbackList<?> list, long waitMs) throws IllegalAccessException {
        long end = SystemClock.uptimeMillis() + waitMs;
        while (SystemClock.uptimeMillis() < end) {
            try {
                Thread.sleep(OWNER_POLL_MS);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                break;
            }
            if (broadcastCount.getInt(list) <= 0) return true;
        }
        return broadcastCount.getInt(list) <= 0;
    }

    /** Logcat line plus one line in the guard log (restarted when it passes LOG_MAX_BYTES). */
    private static void record(String message) {
        Log.w(TAG, label + " " + message);
        File f = logFile;
        if (f == null) return;
        try {
            boolean append = f.length() < LOG_MAX_BYTES;
            FileWriter w = new FileWriter(f, append);
            try {
                w.write(System.currentTimeMillis() + " pid " + android.os.Process.myPid() + " " + message + "\n");
            } finally {
                w.close();
            }
        } catch (Throwable ignored) {
            // The logcat line above is enough; never disturb the service for a log file.
        }
    }
}
