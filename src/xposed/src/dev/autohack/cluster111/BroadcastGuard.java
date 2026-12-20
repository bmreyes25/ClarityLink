package dev.autohack.cluster111;

import android.content.Context;
import android.os.RemoteCallbackList;
import android.util.Log;

import de.robv.android.xposed.XC_MethodHook;
import de.robv.android.xposed.XposedBridge;

import java.io.File;
import java.io.FileWriter;
import java.lang.reflect.Field;
import java.lang.reflect.Method;

/**
 * Keeps the factory media service (mcservice) from wedging its listener lists.
 *
 * Every MediaCoreService broadcast is written as
 *   n = list.beginBroadcast(); for (...) item.onX(...); list.finishBroadcast();
 * inside a try that catches RemoteException but has no finally. When a listener dies or throws
 * during the loop, finishBroadcast() is skipped and the list stays "in a broadcast" for good.
 * Every later beginBroadcast() then throws IllegalStateException. On a Java thread that kills
 * mcservice; on a native callback thread the exception is left pending, and Dalvik aborts at the
 * next class lookup (mcs_modes_changed_notification_cb, mcs_carplay_audio_format_changed_cb).
 * After two such deaths Android stops restarting mcservice, and CarPlay reports no device.
 *
 * The guard runs only in the mcservice process and only on MediaCoreService.mCallbackList, the
 * list in every crash seen (onStrageEvent, onPositionUpdate, modes and audio-format callbacks).
 * Before beginBroadcast() it checks whether a previous broadcast was never finished, the exact
 * condition that would throw, and closes it. mcservice touches that list only inside
 * synchronized (sLockCallbackList) (checked in the decompiled service), so an open broadcast at
 * that point can only be a leaked one, never another thread's broadcast in progress.
 */
final class BroadcastGuard {
    static final String MCSERVICE_PACKAGE = "com.mitsubishielectric.ada.framework.mcservice";
    private static final String SERVICE_CLASS = MCSERVICE_PACKAGE + ".MediaCoreService";
    private static final String TAG = "ClarityLink";
    /** In mcservice's files dir; logcat rotates within minutes here (CarPlay GPS lines). */
    private static final String LOG_NAME = "claritylink_guard.log";
    private static final long LOG_MAX_BYTES = 8192L;

    private static boolean installed = false;
    private static Field broadcastCount;
    private static ClassLoader serviceLoader;
    private static File logFile;
    private static volatile Object guardedList;

    private BroadcastGuard() {}

    static synchronized void install(Context context) {
        if (installed) return;
        installed = true;
        try {
            serviceLoader = context.getClassLoader();
            logFile = new File(context.getFilesDir(), LOG_NAME);
            broadcastCount = RemoteCallbackList.class.getDeclaredField("mBroadcastCount");
            broadcastCount.setAccessible(true);
            Method begin = RemoteCallbackList.class.getDeclaredMethod("beginBroadcast");
            XposedBridge.hookMethod(begin, new XC_MethodHook() {
                @Override
                protected void beforeHookedMethod(MethodHookParam hook) {
                    Object list = serviceList();
                    if (list == null || hook.thisObject != list) return;
                    closeLeakedBroadcast((RemoteCallbackList<?>) hook.thisObject);
                }
            });
            record("guard installed");
        } catch (Throwable t) {
            // Without the guard mcservice runs exactly as shipped.
            record("guard not installed: " + t);
        }
    }

    /**
     * MediaCoreService.mCallbackList, read on first use: by then the service broadcasts, so its
     * class is already initialized and reading the field loads nothing early.
     */
    private static Object serviceList() {
        Object list = guardedList;
        if (list != null) return list;
        try {
            Field f = Class.forName(SERVICE_CLASS, false, serviceLoader).getDeclaredField("mCallbackList");
            f.setAccessible(true);
            list = f.get(null);
            guardedList = list;
        } catch (Throwable t) {
            return null;
        }
        return list;
    }

    private static void closeLeakedBroadcast(RemoteCallbackList<?> list) {
        try {
            // RemoteCallbackList throws exactly when mBroadcastCount > 0 at beginBroadcast().
            int open = broadcastCount.getInt(list);
            if (open <= 0) return;
            list.finishBroadcast();
            record("closed a broadcast left open by a listener failure (" + open + " listeners, "
                    + Thread.currentThread().getName() + ")");
        } catch (Throwable t) {
            // Leave the factory path untouched; it behaves as stock.
            record("guard skipped: " + t);
        }
    }

    /** Logcat line plus one line in the guard log (restarted when it passes LOG_MAX_BYTES). */
    private static void record(String message) {
        Log.w(TAG, "mcservice " + message);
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
            // The logcat line above is enough; never disturb mcservice for a log file.
        }
    }
}
