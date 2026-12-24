package com.kelbyvp.tripplanner;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.content.pm.ServiceInfo;
import android.os.Build;
import android.os.IBinder;

import java.util.concurrent.atomic.AtomicBoolean;

/**
 * Android 13/14+ foreground microphone service keeping voice memory capture
 * alive when the traveler locks the phone screen ashore.
 */
public final class VoiceCaptureForegroundService extends Service {
    public static final String RECORD_AUDIO_PERMISSION = "android.permission.RECORD_AUDIO";
    public static final String CHANNEL_ID = "tp_voice_capture";
    public static final String ACTION_START =
            "com.kelbyvp.tripplanner.action.START_VOICE_CAPTURE";
    public static final String ACTION_STOP =
            "com.kelbyvp.tripplanner.action.STOP_VOICE_CAPTURE";
    public static final int NOTIFICATION_ID = 0x5451;

    private static final AtomicBoolean RUNNING = new AtomicBoolean(false);

    public static boolean isRunning() {
        return RUNNING.get();
    }

    public static boolean start(Context context) {
        if (context == null)
            return false;
        if (context.checkSelfPermission(RECORD_AUDIO_PERMISSION)
                != PackageManager.PERMISSION_GRANTED) {
            return false;
        }
        final Intent intent = new Intent(context, VoiceCaptureForegroundService.class);
        intent.setAction(ACTION_START);
        context.startForegroundService(intent);
        return true;
    }

    public static void stop(Context context) {
        if (context == null)
            return;
        final Intent intent = new Intent(context, VoiceCaptureForegroundService.class);
        intent.setAction(ACTION_STOP);
        context.stopService(intent);
        RUNNING.set(false);
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        if (intent != null && ACTION_STOP.equals(intent.getAction())) {
            stopCaptureForeground();
            return START_NOT_STICKY;
        }
        if (checkSelfPermission(RECORD_AUDIO_PERMISSION)
                != PackageManager.PERMISSION_GRANTED) {
            stopCaptureForeground();
            return START_NOT_STICKY;
        }
        ensureChannel();
        final Notification notification = buildNotification();
        if (Build.VERSION.SDK_INT >= 34) {
            startForeground(NOTIFICATION_ID, notification,
                    ServiceInfo.FOREGROUND_SERVICE_TYPE_MICROPHONE);
        } else {
            startForeground(NOTIFICATION_ID, notification);
        }
        RUNNING.set(true);
        return START_NOT_STICKY;
    }

    @Override
    public void onDestroy() {
        RUNNING.set(false);
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    private void stopCaptureForeground() {
        RUNNING.set(false);
        stopForeground(STOP_FOREGROUND_REMOVE);
        stopSelf();
    }

    private void ensureChannel() {
        final NotificationManager nm =
                (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
        if (nm == null)
            return;
        if (nm.getNotificationChannel(CHANNEL_ID) != null)
            return;
        final NotificationChannel channel = new NotificationChannel(
                CHANNEL_ID,
                "Voice memory capture",
                NotificationManager.IMPORTANCE_LOW);
        channel.setDescription("Keeps voice recording active while the screen is locked.");
        channel.setShowBadge(false);
        nm.createNotificationChannel(channel);
    }

    private Notification buildNotification() {
        PendingIntent contentIntent = null;
        final PackageManager pm = getPackageManager();
        if (pm != null) {
            final Intent launch = pm.getLaunchIntentForPackage(getPackageName());
            if (launch != null) {
                launch.addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP);
                contentIntent = PendingIntent.getActivity(
                        this,
                        NOTIFICATION_ID,
                        launch,
                        PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
            }
        }
        final int iconRes = getApplicationInfo().icon != 0
                ? getApplicationInfo().icon
                : android.R.drawable.ic_btn_speak_now;
        final Notification.Builder builder = new Notification.Builder(this, CHANNEL_ID)
                .setSmallIcon(iconRes)
                .setContentTitle("Recording voice memory")
                .setContentText("Microphone capture stays active while locked")
                .setCategory(Notification.CATEGORY_SERVICE)
                .setOngoing(true);
        if (contentIntent != null)
            builder.setContentIntent(contentIntent);
        return builder.build();
    }
}
