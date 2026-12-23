package com.kelbyvp.tripplanner;

import android.content.Context;
import android.content.SharedPreferences;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;

import java.util.concurrent.atomic.AtomicBoolean;

/**
 * Persists FCM registration tokens in SharedPreferences and forwards them
 * into native C++ once the Qt native library registers its JNI callback.
 */
public final class PushTokenBridge {
    public static final String PREFS_NAME = "tp_push_bridge";
    public static final String KEY_FCM_TOKEN = "fcm_registration_token";
    public static final String KEY_TOKEN_UPDATED_MS = "fcm_token_updated_ms";

    private static final String TAG = "PushTokenBridge";
    private static final AtomicBoolean NATIVE_READY = new AtomicBoolean(false);
    private static volatile String sCachedToken = "";

    private PushTokenBridge() {}

    public static native void nativeOnPushToken(String token);

    public static void onNewToken(Context context, String token) {
        if (token == null)
            return;
        final String trimmed = token.trim();
        if (trimmed.isEmpty())
            return;
        sCachedToken = trimmed;
        if (context != null) {
            final SharedPreferences prefs =
                    context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE);
            prefs.edit()
                    .putString(KEY_FCM_TOKEN, trimmed)
                    .putLong(KEY_TOKEN_UPDATED_MS, System.currentTimeMillis())
                    .apply();
        }
        if (NATIVE_READY.get())
            dispatchToNative(trimmed);
    }

    public static String currentToken(Context context) {
        final String mem = sCachedToken;
        if (mem != null && !mem.isEmpty())
            return mem;
        if (context == null)
            return "";
        final SharedPreferences prefs =
                context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE);
        final String stored = prefs.getString(KEY_FCM_TOKEN, "");
        if (stored != null && !stored.isEmpty()) {
            sCachedToken = stored;
            return stored;
        }
        return "";
    }

    public static void markNativeReady(Context context) {
        NATIVE_READY.set(true);
        final String token = currentToken(context);
        if (!token.isEmpty())
            dispatchToNative(token);
    }

    public static void clearToken(Context context) {
        sCachedToken = "";
        if (context == null)
            return;
        final SharedPreferences prefs =
                context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE);
        prefs.edit()
                .remove(KEY_FCM_TOKEN)
                .remove(KEY_TOKEN_UPDATED_MS)
                .apply();
    }

    private static void dispatchToNative(String token) {
        final Runnable deliver = () -> {
            try {
                nativeOnPushToken(token);
            } catch (UnsatisfiedLinkError err) {
                Log.w(TAG, "nativeOnPushToken not linked yet");
            }
        };
        if (Looper.myLooper() == Looper.getMainLooper()) {
            deliver.run();
        } else {
            new Handler(Looper.getMainLooper()).post(deliver);
        }
    }
}
