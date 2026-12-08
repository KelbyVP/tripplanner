package com.kelbyvp.tripplanner;

import android.app.Activity;
import android.content.Context;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;

import java.util.concurrent.atomic.AtomicBoolean;

/**
 * Android 13+ (API 33+) runtime notification permission helper.
 * Requests android.permission.POST_NOTIFICATIONS once per process on the UI thread.
 */
public final class NotificationPermission {
    public static final String PERMISSION = "android.permission.POST_NOTIFICATIONS";
    private static final int REQUEST_CODE = 0x5450;
    private static final AtomicBoolean REQUESTED = new AtomicBoolean(false);

    private NotificationPermission() {}

    public static boolean isGranted(Context context) {
        if (Build.VERSION.SDK_INT < 33)
            return true;
        if (context == null)
            return false;
        return context.checkSelfPermission(PERMISSION) == PackageManager.PERMISSION_GRANTED;
    }

    public static boolean ensureRequested(Context context) {
        if (Build.VERSION.SDK_INT < 33)
            return true;
        if (isGranted(context))
            return true;
        if (!(context instanceof Activity))
            return false;
        final Activity activity = (Activity) context;
        if (activity.isFinishing() || activity.isDestroyed())
            return false;
        if (!REQUESTED.compareAndSet(false, true))
            return false;
        final Runnable prompt = () -> {
            if (activity.isFinishing() || activity.isDestroyed())
                return;
            if (activity.checkSelfPermission(PERMISSION) == PackageManager.PERMISSION_GRANTED)
                return;
            activity.requestPermissions(new String[]{PERMISSION}, REQUEST_CODE);
        };
        if (Looper.myLooper() == Looper.getMainLooper()) {
            prompt.run();
        } else {
            new Handler(Looper.getMainLooper()).post(prompt);
        }
        return false;
    }
}
