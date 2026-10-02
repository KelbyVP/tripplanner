package com.kelbyvp.tripplanner;

import android.annotation.SuppressLint;
import android.content.Context;
import android.location.Location;
import android.location.LocationManager;

/** The last location the phone already has. Never waits for a new one. */
public final class GpsFix {
    private GpsFix() {}

    @SuppressLint("MissingPermission")
    public static Location lastKnown(Context ctx) {
        if (ctx == null)
            return null;
        final LocationManager lm =
                (LocationManager) ctx.getSystemService(Context.LOCATION_SERVICE);
        if (lm == null)
            return null;
        final String[] providers = {
            LocationManager.GPS_PROVIDER,
            LocationManager.NETWORK_PROVIDER,
            LocationManager.PASSIVE_PROVIDER
        };
        for (String provider : providers) {
            try {
                final Location known = lm.getLastKnownLocation(provider);
                if (known != null)
                    return known;
            } catch (SecurityException ignored) {
                return null;
            }
        }
        return null;
    }
}
