package com.kelbyvp.tripplanner;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.Intent;
import android.os.Bundle;

/**
 * The consent sheet returns here. Qt's activity-result receiver was dropping
 * the grant, so Connect stayed on screen after Allow.
 */
public class DriveConsentActivity extends Activity {
    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        final PendingIntent pending = DriveAuthorizer.pendingConsent();
        if (pending == null) {
            finish();
            return;
        }
        try {
            startIntentSenderForResult(pending.getIntentSender(), 41, null, 0, 0, 0);
        } catch (Exception error) {
            DriveAuthorizer.pendingConsentClear();
            DriveAuthorizer.deliverFailure(error.getMessage());
            finish();
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        DriveAuthorizer.pendingConsentClear();
        if ((requestCode & 0xFFFF) == 41)
            DriveAuthorizer.deliverResult(this, resultCode, data);
        finish();
    }
}
