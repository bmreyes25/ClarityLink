package org.claritylink.android.nav;

import android.app.Presentation;
import android.content.Context;
import android.graphics.Color;
import android.graphics.drawable.ColorDrawable;
import android.hardware.display.DisplayManager;
import android.os.Bundle;
import android.view.Display;
import android.view.Gravity;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.WindowManager;
import android.widget.FrameLayout;
import org.claritylink.renderer.NavigationDisplayProfile;

/** Public-API secondary-display adapter; ambiguous display selection fails closed. */
public final class NavigationPresentation {
    public interface SurfaceListener { void onSurface(Surface surface); }
    private final Context context;
    private final NavigationDisplayProfile profile;
    private final DisplayManager displayManager;
    private final SurfaceListener listener;
    private Candidate presentation;

    public NavigationPresentation(Context context, NavigationDisplayProfile profile) {
        this(context, profile, null);
    }

    public NavigationPresentation(Context context, NavigationDisplayProfile profile,
            SurfaceListener listener) {
        if (context == null || profile == null) throw new IllegalArgumentException("context_and_profile_required");
        this.context = context;
        this.profile = profile;
        this.listener = listener;
        displayManager = (DisplayManager) context.getSystemService(Context.DISPLAY_SERVICE);
    }

    public boolean openIfUnambiguous() {
        close();
        if (displayManager == null) return false;
        Display selected = null;
        Display[] displays = displayManager.getDisplays();
        if (displays == null) return false;
        for (Display display : displays) {
            if (display == null || !display.isValid() || display.getDisplayId() == Display.DEFAULT_DISPLAY) continue;
            if (selected != null) return false;
            selected = display;
        }
        if (selected == null) return false;
        try {
            presentation = new Candidate(context, selected);
            presentation.show();
            return true;
        } catch (RuntimeException failure) {
            close();
            return false;
        }
    }

    public void close() {
        Candidate old = presentation;
        presentation = null;
        if (old != null) {
            notifySurface(null);
            try { old.dismiss(); } catch (RuntimeException ignored) { }
        }
    }

    private final class Candidate extends Presentation implements SurfaceHolder.Callback {
        Candidate(Context context, Display display) { super(context, display); }
        protected void onCreate(Bundle state) {
            super.onCreate(state);
            getWindow().setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
            getWindow().clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
            getWindow().setDimAmount(0f);
            FrameLayout root = new FrameLayout(getContext());
            root.setBackgroundColor(Color.TRANSPARENT);
            SurfaceView video = new SurfaceView(getContext());
            FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(profile.width,
                    profile.height, Gravity.TOP | Gravity.LEFT);
            params.leftMargin = profile.left;
            params.topMargin = profile.top;
            video.setLayoutParams(params);
            video.getHolder().addCallback(this);
            root.addView(video);
            setContentView(root);
        }
        public void surfaceCreated(SurfaceHolder holder) {
            if (presentation == this) notifySurface(holder.getSurface());
        }
        public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) { }
        public void surfaceDestroyed(SurfaceHolder holder) {
            if (presentation == this) notifySurface(null);
        }
    }
    private void notifySurface(Surface surface) {
        if (listener == null) return;
        try { listener.onSurface(surface); }
        catch (RuntimeException ignored) { /* Surface dismissal must continue. */ }
    }
}
