package com.kelbyvp.tripplanner;

import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;

import com.google.android.gms.auth.api.identity.AuthorizationRequest;
import com.google.android.gms.auth.api.identity.AuthorizationResult;
import com.google.android.gms.auth.api.identity.Identity;
import com.google.android.gms.common.api.ApiException;
import com.google.android.gms.common.api.Scope;

import java.util.Collections;

/**
 * Connect Google Drive through the account picker. The Android OAuth client
 * is identified by the package and the signing certificate, so this never
 * sends a custom-scheme redirect.
 */
public final class DriveAuthorizer {
    private DriveAuthorizer() {}

    public static native void nativeOnToken(String token);

    public static native void nativeOnResolution(PendingIntent pending);

    public static native void nativeOnFailure(String message);

    public static native void nativeOnUnresolved();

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
                .addOnSuccessListener(result -> {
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
                .addOnFailureListener(error -> {
                    if (launchResolution)
                        nativeOnFailure(error.getMessage() == null
                                ? "sign-in failed" : error.getMessage());
                    else
                        nativeOnUnresolved();
                });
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
