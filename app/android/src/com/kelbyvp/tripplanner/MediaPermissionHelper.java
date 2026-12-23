package com.kelbyvp.tripplanner;

import android.app.Activity;
import android.content.Context;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;

/**
 * Android 13/14+ (API 33/34+) batched visual media permission helper.
 * Batches READ_MEDIA_IMAGES, READ_MEDIA_VIDEO, and API 34+
 * READ_MEDIA_VISUAL_USER_SELECTED in a single runtime permission prompt.
 */
public final class MediaPermissionHelper {
    public static final String READ_MEDIA_IMAGES =
            "android.permission.READ_MEDIA_IMAGES";
    public static final String READ_MEDIA_VIDEO =
            "android.permission.READ_MEDIA_VIDEO";
    public static final String READ_MEDIA_VISUAL_USER_SELECTED =
            "android.permission.READ_MEDIA_VISUAL_USER_SELECTED";

    public static final int ACCESS_NONE = 0;
    public static final int ACCESS_PARTIAL = 1;
    public static final int ACCESS_FULL = 2;

    private static final int REQUEST_CODE = 0x5452;

    private MediaPermissionHelper() {}

    public static int accessLevel(Context context) {
        if (Build.VERSION.SDK_INT < 33)
            return ACCESS_FULL;
        if (context == null)
            return ACCESS_NONE;
        final boolean hasImages = context.checkSelfPermission(READ_MEDIA_IMAGES)
                == PackageManager.PERMISSION_GRANTED;
        final boolean hasVideo = context.checkSelfPermission(READ_MEDIA_VIDEO)
                == PackageManager.PERMISSION_GRANTED;
        if (hasImages && hasVideo)
            return ACCESS_FULL;
        if (hasImages || hasVideo)
            return ACCESS_PARTIAL;
        if (Build.VERSION.SDK_INT >= 34
                && context.checkSelfPermission(READ_MEDIA_VISUAL_USER_SELECTED)
                        == PackageManager.PERMISSION_GRANTED) {
            return ACCESS_PARTIAL;
        }
        return ACCESS_NONE;
    }

    public static boolean hasAnyVisualAccess(Context context) {
        return accessLevel(context) != ACCESS_NONE;
    }

    public static boolean hasFullVisualAccess(Context context) {
        return accessLevel(context) == ACCESS_FULL;
    }

    public static String[] batchedPermissions() {
        if (Build.VERSION.SDK_INT >= 34) {
            return new String[]{
                READ_MEDIA_IMAGES,
                READ_MEDIA_VIDEO,
                READ_MEDIA_VISUAL_USER_SELECTED
            };
        }
        return new String[]{
            READ_MEDIA_IMAGES,
            READ_MEDIA_VIDEO
        };
    }

    public static boolean requestVisualMediaBatch(Context context) {
        if (Build.VERSION.SDK_INT < 33)
            return true;
        if (hasFullVisualAccess(context))
            return true;
        if (!(context instanceof Activity))
            return false;
        final Activity activity = (Activity) context;
        if (activity.isFinishing() || activity.isDestroyed())
            return false;
        final String[] permissions = batchedPermissions();
        final Runnable prompt = () -> {
            if (activity.isFinishing() || activity.isDestroyed())
                return;
            activity.requestPermissions(permissions, REQUEST_CODE);
        };
        if (Looper.myLooper() == Looper.getMainLooper()) {
            prompt.run();
        } else {
            new Handler(Looper.getMainLooper()).post(prompt);
        }
        return false;
    }
}
