package org.claritylink.android.nav;

import android.app.Activity;
import android.os.Bundle;
import android.view.Surface;
import android.view.Gravity;
import android.widget.TextView;
import org.claritylink.renderer.NavigationDisplayProfile;

/** Disabled-by-default navigation candidate. No receiver or media source is bundled. */
public final class NavigationOnlyActivity extends Activity {
    private NavigationPresentation navigationPresentation;
    private NavigationVideoSession videoSession;
    private Surface currentSurface;

    protected void onCreate(Bundle state) {
        super.onCreate(state);
        TextView status = new TextView(this);
        status.setText("ClarityLink navigation candidate\nNo authorized media input configured");
        status.setGravity(Gravity.CENTER);
        status.setTextColor(0xffffffff);
        status.setBackgroundColor(0xff000000);
        setContentView(status);
        synchronized (this) { videoSession = new NavigationVideoSession(null); }
        navigationPresentation = new NavigationPresentation(this,
                NavigationDisplayProfile.provisionalCivic(), new NavigationPresentation.SurfaceListener() {
                    public void onSurface(Surface surface) {
                        updateSurface(surface);
                    }
                });
        navigationPresentation.openIfUnambiguous();
    }

    // Serialize Surface snapshots with adapter calls, including startup and withdrawal.
    private synchronized void updateSurface(Surface surface) {
        if (videoSession == null) return;
        currentSurface = surface;
        if (videoSession.generation() > 0) videoSession.surfaceChanged(surface);
    }

    /**
     * Entry point for a separately authorized media adapter. The caller supplies clear
     * Annex-B codec configuration and access units; this activity implements no receiver
     * interception, authentication, or media acquisition.
     */
    public synchronized void beginAuthorizedStream(int width, int height, byte[] spsPps, long generation) {
        if (videoSession == null) throw new IllegalStateException("activity_not_ready");
        videoSession.connect(width, height, spsPps, currentSurface, generation);
    }

    public synchronized H264StartupQueue.OfferResult submitAuthorizedAccessUnit(byte[] accessUnit,
            long presentationTimeUs, long generation) {
        if (videoSession == null) return H264StartupQueue.OfferResult.CLOSED;
        return videoSession.submit(accessUnit, presentationTimeUs, generation);
    }

    public synchronized long activeStreamGeneration() {
        return videoSession == null ? 0L : videoSession.generation();
    }

    public synchronized void endAuthorizedStream() {
        if (videoSession != null) videoSession.disconnect();
    }

    protected void onDestroy() {
        synchronized (this) {
            if (videoSession != null) videoSession.close();
            videoSession = null;
            currentSurface = null;
        }
        if (navigationPresentation != null) navigationPresentation.close();
        navigationPresentation = null;
        super.onDestroy();
    }
}
