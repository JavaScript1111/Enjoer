package com.obsidiancore.studio;

import android.content.Context;
import android.content.Intent;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.speech.RecognitionListener;
import android.speech.RecognizerIntent;
import android.speech.SpeechRecognizer;
import android.speech.tts.TextToSpeech;
import android.speech.tts.UtteranceProgressListener;
import android.speech.tts.Voice;
import android.util.Log;
import java.util.ArrayList;
import java.util.Locale;
import java.util.Set;

/**
 * On-device speech I/O for the background voice mode.
 * Uses the system SpeechRecognizer (STT) and TextToSpeech (TTS) engines;
 * the "AI" brain is the local GGUF model driven by AgentRuntime.
 * All callbacks are delivered on the main thread.
 */
final class VoiceEngine {
    interface Listener {
        void onListeningStarted();
        void onSpeechRecognized(String text);
        /** retryable=true means the voice loop may re-listen automatically (silence / no match). */
        void onRecognitionError(String message, boolean retryable);
        void onSpeakFinished();
    }

    private final Context appContext;
    private final Listener listener;
    private final Handler mainHandler = new Handler(Looper.getMainLooper());

    private static final String TAG = "ObsidianVoiceEngine";

    private TextToSpeech tts;
    private volatile boolean ttsReady = false;
    private SpeechRecognizer recognizer;

    VoiceEngine(Context context, Listener listener) {
        this.appContext = context.getApplicationContext();
        this.listener = listener;
        initTts();
    }

    private void initTts() {
        try {
            tts = new TextToSpeech(appContext, status -> {
                if (status == TextToSpeech.SUCCESS && tts != null) {
                    Locale target = Locale.getDefault();
                    int r = tts.setLanguage(target);
                    if (r == TextToSpeech.LANG_MISSING_DATA || r == TextToSpeech.LANG_NOT_SUPPORTED) {
                        // Fall back to Russian, then to US English, so we never stay silent.
                        target = new Locale("ru");
                        int ru = tts.setLanguage(target);
                        if (ru == TextToSpeech.LANG_MISSING_DATA || ru == TextToSpeech.LANG_NOT_SUPPORTED) {
                            target = Locale.US;
                            tts.setLanguage(target);
                        }
                    }
                    selectMaleVoice(target);
                    tts.setSpeechRate(1.0f);
                    tts.setOnUtteranceProgressListener(new UtteranceProgressListener() {
                        @Override public void onStart(String utteranceId) {
                            // No-op: the service flips its state to SPEAKING right before calling speak().
                        }
                        @Override public void onDone(String utteranceId) {
                            notifySpeakFinished();
                        }
                        @Override public void onError(String utteranceId) {
                            notifySpeakFinished();
                        }
                    });
                    ttsReady = true;
                }
            });
        } catch (Exception e) {
            ttsReady = false;
        }
    }

    private void notifySpeakFinished() {
        mainHandler.post(listener::onSpeakFinished);
    }

    /**
     * Best-effort pick of a male voice from the engine's catalog. Android TTS does not expose
     * gender in the public API, so we score by name heuristics: any "female" marker rejects
     * the voice, "male" markers and offline (local) voices score higher. If no male voice
     * matches the chosen language of the engine, we keep the engine's default voice.
     */
    private void selectMaleVoice(Locale target) {
        try {
            Set<Voice> voices = tts.getVoices();
            if (voices == null || voices.isEmpty()) return;
            String wantLang = target == null ? "" : target.getLanguage().toLowerCase(Locale.US);
            Voice best = null;
            long bestScore = -1;
            for (Voice v : voices) {
                if (v == null || v.getLocale() == null) continue;
                if (!v.getLocale().getLanguage().toLowerCase(Locale.US).equals(wantLang)) continue;
                String name = v.getName() == null ? "" : v.getName().toLowerCase(Locale.US);
                if (name.contains("female")) continue;
                boolean male = name.contains("male")                    // e.g. Samsung / engine-specific names
                    || name.matches(".*(?:wavenet|neural|neural2|standard|premium|enhanced)[-#][bd]([^a-z].*)?$")
                    || name.matches(".*[-(](?:b|d)([-)].*)?$");          // ...-b-, ...-d- male letter codes
                if (!male) continue;
                long score = 1000L + Math.max(0, v.getQuality());        // Male + quality (100..500)
                if (name.contains("local")) score += 50;                 // Prefer offline voices
                if (target.getCountry() != null && !target.getCountry().isEmpty()
                    && target.getCountry().equalsIgnoreCase(v.getLocale().getCountry())) {
                    score += 25;
                }
                if (score > bestScore) {
                    bestScore = score;
                    best = v;
                }
            }
            if (best != null && tts.setVoice(best) == TextToSpeech.SUCCESS) {
                Log.i(TAG, "Male TTS voice selected: " + best.getName());
            } else if (best == null) {
                Log.i(TAG, "No explicit male voice found for '" + wantLang + "'; keeping engine default");
            }
        } catch (Exception e) {
            Log.w(TAG, "Male voice selection failed, keeping engine default", e);
        }
    }

    /** Speaks text aloud; onSpeakFinished fires when the utterance ends (or fails). */
    void speak(final String text) {
        mainHandler.post(() -> {
            String safe = text == null ? "" : text.trim();
            if (safe.isEmpty() || !ttsReady || tts == null) {
                notifySpeakFinished();
                return;
            }
            try {
                String utteranceId = "obsidian_voice_" + System.currentTimeMillis();
                tts.speak(safe, TextToSpeech.QUEUE_FLUSH, null, utteranceId);
            } catch (Exception e) {
                notifySpeakFinished();
            }
        });
    }

    void stopSpeaking() {
        mainHandler.post(() -> {
            try {
                if (tts != null) tts.stop();
            } catch (Exception ignored) {
            }
        });
    }

    /** Starts the system speech recognizer once. Call from any thread; work is posted to main. */
    void startListening() {
        mainHandler.post(() -> {
            destroyRecognizer();
            boolean available;
            try {
                available = SpeechRecognizer.isRecognitionAvailable(appContext);
            } catch (Exception e) {
                available = false;
            }
            if (!available) {
                listener.onRecognitionError(
                    "На этом устройстве нет службы распознавания речи (например, Google).", false);
                return;
            }
            try {
                recognizer = SpeechRecognizer.createSpeechRecognizer(appContext);
            } catch (Exception e) {
                listener.onRecognitionError("Не удалось запустить распознавание: " + e.getMessage(), false);
                return;
            }
            recognizer.setRecognitionListener(new RecognitionListener() {
                @Override public void onReadyForSpeech(Bundle params) {
                    listener.onListeningStarted();
                }

                @Override public void onBeginningOfSpeech() {
                    // No-op
                }

                @Override public void onRmsChanged(float rmsdB) {
                    // No-op
                }

                @Override public void onBufferReceived(byte[] buffer) {
                    // No-op
                }

                @Override public void onEndOfSpeech() {
                    // No-op; results or onError will follow.
                }

                @Override public void onError(int error) {
                    String msg = messageForError(error);
                    boolean retryable = error == SpeechRecognizer.ERROR_NO_MATCH
                        || error == SpeechRecognizer.ERROR_SPEECH_TIMEOUT
                        || error == SpeechRecognizer.ERROR_RECOGNIZER_BUSY
                        || error == SpeechRecognizer.ERROR_CLIENT;
                    boolean noPermission = error == SpeechRecognizer.ERROR_INSUFFICIENT_PERMISSIONS;
                    destroyRecognizer();
                    listener.onRecognitionError(msg, retryable && !noPermission);
                }

                @Override public void onResults(Bundle results) {
                    String text = "";
                    ArrayList<String> matches =
                        results != null ? results.getStringArrayList(SpeechRecognizer.RESULTS_RECOGNITION) : null;
                    if (matches != null && !matches.isEmpty()) {
                        text = matches.get(0) == null ? "" : matches.get(0).trim();
                    }
                    destroyRecognizer();
                    if (text.isEmpty()) {
                        listener.onRecognitionError("Ничего не расслышал — повторите, пожалуйста.", true);
                    } else {
                        listener.onSpeechRecognized(text);
                    }
                }

                @Override public void onPartialResults(Bundle partialResults) {
                    // No-op
                }

                @Override public void onEvent(int eventType, Bundle params) {
                    // No-op
                }
            });
            Intent intent = new Intent(RecognizerIntent.ACTION_RECOGNIZE_SPEECH);
            intent.putExtra(RecognizerIntent.EXTRA_LANGUAGE_MODEL,
                RecognizerIntent.LANGUAGE_MODEL_FREE_FORM);
            intent.putExtra(RecognizerIntent.EXTRA_LANGUAGE, Locale.getDefault().toLanguageTag());
            intent.putExtra(RecognizerIntent.EXTRA_MAX_RESULTS, 1);
            intent.putExtra(RecognizerIntent.EXTRA_PARTIAL_RESULTS, false);
            try {
                recognizer.startListening(intent);
            } catch (Exception e) {
                destroyRecognizer();
                listener.onRecognitionError("Распознавание не стартует: " + e.getMessage(), false);
            }
        });
    }

    void stopListening() {
        mainHandler.post(this::destroyRecognizer);
    }

    private void destroyRecognizer() {
        if (recognizer != null) {
            try { recognizer.cancel(); } catch (Exception ignored) { }
            try { recognizer.destroy(); } catch (Exception ignored) { }
            recognizer = null;
        }
    }

    private static String messageForError(int error) {
        switch (error) {
            case SpeechRecognizer.ERROR_AUDIO:
                return "Ошибка аудио-ввода.";
            case SpeechRecognizer.ERROR_CLIENT:
            case SpeechRecognizer.ERROR_RECOGNIZER_BUSY:
                return "Служба распознавания занята.";
            case SpeechRecognizer.ERROR_INSUFFICIENT_PERMISSIONS:
                return "Нет разрешения на микрофон.";
            case SpeechRecognizer.ERROR_NETWORK:
            case SpeechRecognizer.ERROR_NETWORK_TIMEOUT:
                return "Нет сети для службы распознавания.";
            case SpeechRecognizer.ERROR_NO_MATCH:
                return "Речь не распознана — повторите.";
            case SpeechRecognizer.ERROR_SERVER:
                return "Ошибка сервера распознавания.";
            case SpeechRecognizer.ERROR_SPEECH_TIMEOUT:
                return "Тишина… говорите громче.";
            case SpeechRecognizer.ERROR_LANGUAGE_NOT_SUPPORTED:
                return "Язык не поддерживается службой распознавания.";
            default:
                return "Ошибка распознавания (" + error + ").";
        }
    }

    void destroy() {
        stopListening();
        stopSpeaking();
        mainHandler.post(() -> {
            ttsReady = false;
            try {
                if (tts != null) {
                    tts.shutdown();
                }
            } catch (Exception ignored) {
            }
            tts = null;
        });
    }
}
