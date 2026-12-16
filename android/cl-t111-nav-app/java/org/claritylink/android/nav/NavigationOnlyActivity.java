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
        videoSession = new NavigationVideoSession(null);
        navigationPresentation = new NavigationPresentation(this,
                NavigationDisplayProfile.provisionalCivic(), new NavigationPresentation.SurfaceListener() {
                    public void onSurface(Surface surface) {
                        currentSurface = surface;
                        if (videoSession != null && videoSession.generation() > 0)
                            videoSession.surfaceChanged(surface);
                    }
                });
        navigationPresentation.openIfUnambiguous();
    }

    /**
     * Entry point for a separately authorized media adapter. The caller supplies clear
     * Annex-B codec configuration and access units; this activity implements no receiver
     * interception, authentication, or media acquisition.
     */
    public void beginAuthorizedStream(int width, int height, byte[] spsPps, long generation) {
        if (videoSession == null) throw new IllegalStateException("activity_not_ready");
        videoSession.connect(width, height, spsPps, currentSurface, generation);
    }

    public H264StartupQueue.OfferResult submitAuthorizedAccessUnit(byte[] accessUnit,
            long presentationTimeUs, long generation) {
        if (videoSession == null) return H264StartupQueue.OfferResult.CLOSED;
        return videoSession.submit(accessUnit, presentationTimeUs, generation);
    }

    public long activeStreamGeneration() {
        return videoSession == null ? 0L : videoSession.generation();
    }

    public void endAuthorizedStream() {
        if (videoSession != null) videoSession.disconnect();
    }

    protected void onDestroy() {
        if (navigationPresentation != null) navigationPresentation.close();
        navigationPresentation = null;
        if (videoSession != null) videoSession.close();
        videoSession = null;
        currentSurface = null;
        super.onDestroy();
    }
}
