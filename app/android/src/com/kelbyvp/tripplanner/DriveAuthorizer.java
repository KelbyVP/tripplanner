package com.kelbyvp.tripplanner;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;

import com.google.android.gms.auth.api.identity.AuthorizationRequest;
import com.google.android.gms.auth.api.identity.AuthorizationResult;
import com.google.android.gms.auth.api.identity.Identity;
import com.google.android.gms.common.api.ApiException;
import com.google.android.gms.common.api.Scope;

import java.util.Collections;
import java.util.concurrent.Executor;

/**
 * Connect Google Drive through the account picker. The Android OAuth client
 * is identified by the package and the signing certificate, so this never
 * sends a custom-scheme redirect.
 */
public final class DriveAuthorizer {
    private static final String TAG = "DriveAuthorizer";
    private static final Executor MAIN =
            command -> new Handler(Looper.getMainLooper()).post(command);
    private static PendingIntent sPending;

    private DriveAuthorizer() {}

    public static native void nativeOnToken(String token);

    public static native void nativeOnResolution(PendingIntent pending);

    public static native void nativeOnFailure(String message);

    public static native void nativeOnUnresolved();

    public static native void nativeOnSheetClosed();

    static PendingIntent pendingConsent() {
        return sPending;
    }

    static void pendingConsentClear() {
        sPending = null;
    }

    public static void begin(Context context) {
        authorize(context, true);
    }

    /** Ask again after the sheet closes. A grant returns a token. No grant stays quiet. */
    public static void poll(Context context) {
        authorize(context, false);
    }

    private static void authorize(Context context, boolean launchResolution) {
        final AuthorizationRequest request = AuthorizationRequest.builder()
                .setRequestedScopes(Collections.singletonList(
                        new Scope("https://www.googleapis.com/auth/drive.file")))
                .build();
        Identity.getAuthorizationClient(context)
                .authorize(request)
                .addOnSuccessListener(MAIN, result -> {
                    if (result.hasResolution()) {
                        if (!launchResolution) {
                            nativeOnUnresolved();
                            return;
                        }
                        final PendingIntent pending = result.getPendingIntent();
                        if (pending == null)
                            nativeOnFailure("no consent screen");
                        else
                            nativeOnResolution(pending);
                    } else {
                        final String token = result.getAccessToken();
                        if (token == null || token.isEmpty()) {
                            if (launchResolution)
                                nativeOnFailure("no token");
                            else
                                nativeOnUnresolved();
                        } else {
                            nativeOnToken(token);
                        }
                    }
                })
                .addOnFailureListener(MAIN, error -> {
                    final String message = error.getMessage() == null
                            ? "sign-in failed" : error.getMessage();
                    Log.w(TAG, message);
                    if (launchResolution)
                        nativeOnFailure(message);
                    else
                        nativeOnUnresolved();
                });
    }

    /** Opens the account sheet. The result comes back to DriveConsentActivity. */
    public static void launchConsent(Context context, PendingIntent pending) {
        if (context == null || pending == null) {
            nativeOnFailure("no consent screen");
            return;
        }
        sPending = pending;
        final Intent intent = new Intent(context, DriveConsentActivity.class);
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        MAIN.execute(() -> {
            try {
                context.startActivity(intent);
            } catch (Exception error) {
                sPending = null;
                nativeOnFailure(error.getMessage() == null
                        ? "sign-in failed" : error.getMessage());
            }
        });
    }

    public static void deliverResult(Context context, int resultCode, Intent data) {
        if (resultCode == Activity.RESULT_OK && data != null) {
            final String token = tokenFromIntent(context, data);
            if (token != null && !token.isEmpty()) {
                nativeOnToken(token);
                return;
            }
        }
        nativeOnSheetClosed();
    }

    public static void deliverFailure(String message) {
        nativeOnFailure(message == null ? "sign-in failed" : message);
    }

    public static String tokenFromIntent(Context context, Intent data) {
        try {
            final AuthorizationResult result =
                    Identity.getAuthorizationClient(context).getAuthorizationResultFromIntent(data);
            return result.getAccessToken();
        } catch (ApiException error) {
            return null;
        }
    }
}
