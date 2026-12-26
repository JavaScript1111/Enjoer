package com.obsidiancore.studio;

import android.Manifest;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.content.pm.ServiceInfo;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.os.Build;
import android.os.IBinder;
import android.os.Looper;
import android.os.PowerManager;
import android.os.Handler;
import androidx.core.app.NotificationCompat;
import androidx.core.content.ContextCompat;
import java.io.File;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * Foreground service that keeps Obsidian AI alive in the background and runs the
 * voice conversation loop: user speaks -> local GGUF model thinks -> answer is spoken aloud.
 *
 * Requires RECORD_AUDIO (microphone, foregroundServiceType="microphone").
 * The service survives the Activity being closed; it stops when the user taps
 * "Выключить" in the notification or toggles Voice off in the app.
 */
public class AgentVoiceService extends Service {
    public static final String ACTION_START = "com.obsidiancore.studio.action.VOICE_START";
    public static final String ACTION_STOP = "com.obsidiancore.studio.action.VOICE_STOP";

    /** Broadcast emitted so an open MainActivity can append voice turns to the chat. */
    public static final String ACTION_VOICE_EVENT = "com.obsidiancore.studio.VOICE_EVENT";
    public static final String EXTRA_TYPE = "type"; // "user" | "assistant"
    public static final String EXTRA_TEXT = "text";

    private static final String PREFS_NAME = "obsidian_ai_prefs";
    private static final String PREF_VOICE_ENABLED = "voice_mode_enabled";
    private static final String CHANNEL_ID = "obsidian_voice_channel";
    private static final int NOTIFICATION_ID = 4201;

    private final Handler mainHandler = new Handler(Looper.getMainLooper());
    private final ExecutorService aiExec = Executors.newSingleThreadExecutor();
    private final AgentRuntime agent = new AgentRuntime();

    private SharedPreferences prefs;
    private VoiceEngine voiceEngine;
    private PowerManager.WakeLock wakeLock;
    private AudioManager audioManager;
    private AudioFocusRequest audioFocusRequest; // API 26+

    private final AtomicBoolean voiceLoopEnabled = new AtomicBoolean(false);
    private final AtomicBoolean agentBusy = new AtomicBoolean(false);
    private final AtomicBoolean speaking = new AtomicBoolean(false);

    @Override
    public void onCreate() {
        super.onCreate();
        prefs = getSharedPreferences(PREFS_NAME, MODE_PRIVATE);
        audioManager = (AudioManager) getSystemService(Context.AUDIO_SERVICE);

        PowerManager pm = (PowerManager) getSystemService(Context.POWER_SERVICE);
        wakeLock = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "obsidian_ai:voice");
        wakeLock.setReferenceCounted(false);
        wakeLock.acquire(4L * 60L * 60L * 1000L); // up to 4 hours per foreground session

        createChannel();

        voiceEngine = new VoiceEngine(this, new VoiceEngine.Listener() {
            @Override public void onListeningStarted() {
                updateNotification("Слушаю… говорите");
            }

            @Override public void onSpeechRecognized(String text) {
                broadcastChatEvent("user", text);
                runAgent(text);
            }

            @Override public void onRecognitionError(String message, boolean retryable) {
                if (!voiceLoopEnabled.get()) return;
                if (retryable) {
                    updateNotification(message + " Слушаю дальше…");
                    mainHandler.postDelayed(AgentVoiceService.this::maybeStartListening, 700);
                } else {
                    updateNotification(message);
                }
            }

            @Override public void onSpeakFinished() {
                speaking.set(false);
                abandonAudioFocus();
                if (!voiceLoopEnabled.get()) return;
                updateNotification("Слушаю… говорите");
                maybeStartListening();
            }
        });

        startForegroundCompat("Фоновый режим готов");
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        String action = intent != null ? intent.getAction() : ACTION_START;
        if (ACTION_STOP.equals(action)) {
            stopVoiceMode();
            return START_NOT_STICKY;
        }
        voiceLoopEnabled.set(true);
        prefs.edit().putBoolean(PREF_VOICE_ENABLED, true).apply();
        updateNotification("Запускаю голосовой режим…");
        maybeStartListening();
        // NOT_STICKY: never resurrect the mic service silently after process death;
        // it re-enables on the next app launch (user is asked for mic there).
        return START_NOT_STICKY;
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    @Override
    public void onDestroy() {
        voiceLoopEnabled.set(false);
        try { agent.abort(); } catch (Exception ignored) { }
        aiExec.shutdownNow();
        if (voiceEngine != null) {
            voiceEngine.destroy();
        }
        abandonAudioFocus();
        if (wakeLock != null && wakeLock.isHeld()) {
            try { wakeLock.release(); } catch (Exception ignored) { }
        }
        super.onDestroy();
    }

    // ------------------------------------------------------------------ loop

    private void maybeStartListening() {
        mainHandler.post(() -> {
            if (!voiceLoopEnabled.get() || agentBusy.get() || speaking.get()) return;
            if (ContextCompat.checkSelfPermission(this, Manifest.permission.RECORD_AUDIO)
                != PackageManager.PERMISSION_GRANTED) {
                updateNotification("Нужно разрешение микрофона — включите его в приложении");
                return;
            }
            if (voiceEngine != null) voiceEngine.startListening();
        });
    }

    private void runAgent(final String userText) {
        if (agentBusy.getAndSet(true)) return;
        updateNotification("Думаю…");
        aiExec.execute(() -> {
            String token = prefs.getString("github_token", "");
            String owner = prefs.getString("active_owner", "");
            String repo = prefs.getString("active_repo", "");
            String branch = prefs.getString("active_branch", "main");
            float temperature = prefs.getFloat("temperature", 0.15f);
            int coolDelayMs = prefs.getInt("cool_delay_ms", 0);
            RepoWorkspace ws = workspaceFor(owner, repo);

            agent.runTurn(userText, token, ws, owner, repo, branch,
                8, temperature, coolDelayMs, true /* autoPush */, true /* voiceMode */,
                new AgentRuntime.Listener() {
                    @Override public void onStatus(String status) {
                        updateNotification("Думаю… " + trim(status, 60));
                    }

                    @Override public void onStreamToken(String tok) {
                        updateNotification("Пишу ответ…");
                    }

                    @Override public void onCodeMessage(String title, String lang, String code) {
                        updateNotification("Изменил: " + trim(title, 60));
                    }

                    @Override public void onBlocked(String toolName, String reason) {
                        updateNotification("Safety Guard: действие заблокировано");
                    }

                    @Override public void onAssistantMessage(String message) {
                        agentBusy.set(false);
                        broadcastChatEvent("assistant", message);
                        speak(message);
                    }

                    @Override public void onError(String error) {
                        agentBusy.set(false);
                        String msg = "Ошибка. " + trim(error, 160);
                        broadcastChatEvent("assistant", msg);
                        speak(msg);
                    }

                    @Override public void onRepoChanged() {
                        // Workspace refresh is handled by the UI when it is open.
                    }
                });
        });
    }

    private void speak(final String text) {
        speaking.set(true);
        updateNotification("Отвечаю голосом…");
        requestAudioFocusDuck();
        if (voiceEngine != null) voiceEngine.speak(text);
    }

    private void stopVoiceMode() {
        voiceLoopEnabled.set(false);
        prefs.edit().putBoolean(PREF_VOICE_ENABLED, false).apply();
        if (voiceEngine != null) {
            voiceEngine.stopListening();
            voiceEngine.stopSpeaking();
        }
        abandonAudioFocus();
        agent.abort();
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.N) {
            stopForeground(Service.STOP_FOREGROUND_REMOVE);
        } else {
            //noinspection deprecation
            stopForeground(true);
        }
        stopSelf();
    }

    // ------------------------------------------------------------- helpers

    private RepoWorkspace workspaceFor(String owner, String repo) {
        if (owner == null || owner.isEmpty() || repo == null || repo.isEmpty()) return null;
        String safe = (owner + "__" + repo).replaceAll("[^a-zA-Z0-9._-]", "_");
        return new RepoWorkspace(new File(new File(getFilesDir(), "repos"), safe));
    }

    private void broadcastChatEvent(String type, String text) {
        try {
            Intent i = new Intent(ACTION_VOICE_EVENT);
            i.setPackage(getPackageName());
            i.putExtra(EXTRA_TYPE, type);
            i.putExtra(EXTRA_TEXT, text);
            sendBroadcast(i);
        } catch (Exception ignored) {
            // The assistant still speaks; chat mirroring is best-effort.
        }
    }

    private static String trim(String s, int max) {
        if (s == null) return "";
        String oneLine = s.replace('\n', ' ').trim();
        return oneLine.length() > max ? oneLine.substring(0, max) + "…" : oneLine;
    }

    private void requestAudioFocusDuck() {
        if (audioManager == null) return;
        try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                AudioAttributes attrs = new AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_ASSISTANT)
                    .setContentType(AudioAttributes.CONTENT_TYPE_SPEECH)
                    .build();
                audioFocusRequest = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN_TRANSIENT_MAY_DUCK)
                    .setAudioAttributes(attrs)
                    .setOnAudioFocusChangeListener(focusChange -> { /* no-op */ })
                    .build();
                audioManager.requestAudioFocus(audioFocusRequest);
            } else {
                //noinspection deprecation
                audioManager.requestAudioFocus(null, AudioManager.STREAM_MUSIC,
                    AudioManager.AUDIOFOCUS_GAIN_TRANSIENT_MAY_DUCK);
            }
        } catch (Exception ignored) {
            // Audio focus is best-effort; TTS still plays.
        }
    }

    private void abandonAudioFocus() {
        if (audioManager == null) return;
        try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O && audioFocusRequest != null) {
                audioManager.abandonAudioFocusRequest(audioFocusRequest);
                audioFocusRequest = null;
            } else {
                //noinspection deprecation
                audioManager.abandonAudioFocus(null);
            }
        } catch (Exception ignored) {
        }
    }

    // ------------------------------------------------------- notification

    private void createChannel() {
        NotificationChannel channel = new NotificationChannel(
            CHANNEL_ID, "Obsidian AI — голосовой режим", NotificationManager.IMPORTANCE_LOW);
        channel.setDescription("Держит агента в фоне и голосовой диалог");
        channel.setShowBadge(false);
        NotificationManager nm = getSystemService(NotificationManager.class);
        if (nm != null) nm.createNotificationChannel(channel);
    }

    private void startForegroundCompat(String text) {
        Notification notification = buildNotification(text);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            startForeground(NOTIFICATION_ID, notification, ServiceInfo.FOREGROUND_SERVICE_TYPE_MICROPHONE);
        } else {
            startForeground(NOTIFICATION_ID, notification);
        }
    }

    private void updateNotification(String text) {
        try {
            NotificationManager nm = getSystemService(NotificationManager.class);
            if (nm != null) nm.notify(NOTIFICATION_ID, buildNotification(text));
        } catch (Exception ignored) {
        }
    }

    private Notification buildNotification(String text) {
        Intent openIntent = new Intent(this, MainActivity.class);
        openIntent.setFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP | Intent.FLAG_ACTIVITY_CLEAR_TOP);
        PendingIntent openPi = PendingIntent.getActivity(
            this, 1, openIntent, PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);

        Intent stopIntent = new Intent(this, AgentVoiceService.class);
        stopIntent.setAction(ACTION_STOP);
        PendingIntent stopPi = PendingIntent.getService(
            this, 2, stopIntent, PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);

        return new NotificationCompat.Builder(this, CHANNEL_ID)
            .setSmallIcon(R.drawable.ic_voice_mic)
            .setContentTitle("Obsidian AI — голосовой режим")
            .setContentText(trim(text, 80))
            .setStyle(new NotificationCompat.BigTextStyle().bigText(trim(text, 200)))
            .setOngoing(true)
            .setOnlyAlertOnce(true)
            .setContentIntent(openPi)
            .addAction(R.drawable.ic_voice_mic, "Выключить", stopPi)
            .build();
    }
}
