package com.kelbyvp.tripplanner;

import android.annotation.SuppressLint;
import android.content.Context;
import android.location.Location;
import android.location.LocationListener;
import android.location.LocationManager;
import android.os.Bundle;
import android.os.Looper;

import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicReference;

/** One GPS or network fix. Last-known is empty until something asks. */
public final class GpsFix {
    private GpsFix() {}

    @SuppressLint("MissingPermission")
    public static Location current(Context ctx) {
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
        final AtomicReference<Location> box = new AtomicReference<>();
        final CountDownLatch latch = new CountDownLatch(1);
        final LocationListener listener = new LocationListener() {
            @Override
            public void onLocationChanged(Location location) {
                box.set(location);
                latch.countDown();
            }

            @Override
            public void onStatusChanged(String provider, int status, Bundle extras) {}

            @Override
            public void onProviderEnabled(String provider) {}

            @Override
            public void onProviderDisabled(String provider) {}
        };
        try {
            lm.requestLocationUpdates(LocationManager.NETWORK_PROVIDER, 0, 0,
                    listener, Looper.getMainLooper());
            latch.await(4, TimeUnit.SECONDS);
        } catch (Exception ignored) {
            return null;
        } finally {
            try {
                lm.removeUpdates(listener);
            } catch (Exception ignored) {
            }
        }
        return box.get();
    }
}
