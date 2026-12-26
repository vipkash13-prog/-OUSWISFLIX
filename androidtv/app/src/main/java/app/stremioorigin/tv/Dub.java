package app.stremioorigin.tv;

import android.content.Intent;
import android.os.Bundle;
import android.speech.tts.TextToSpeech;
import android.speech.tts.UtteranceProgressListener;
import android.speech.tts.Voice;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.Set;

/* OUSWISFLIX: the Arabic auto-dub's voice: the TV's own speech engine (Android's, on the TV, free, with no network), asked
   only once the dub is turned on. The native side (src/screens/player.c, dub_*) says what to read and when; this reads
   it with the Arabic voice chosen, at the speed asked, and tells whether it is still speaking. */
public final class Dub {
    private static TextToSpeech tts;
    private static volatile int state;          /* 0 starting, 1 ready with an Arabic voice, -1 no Arabic voice, -2 no engine */
    private static volatile boolean speaking;
    private static final List<Voice> arVoices = new ArrayList<>();
    private static volatile String chosen = "";

    /* starts the engine (once); its answer comes later: state() */
    public static void start(int unused) {
        final MainActivity a = MainActivity.self; if (a == null || tts != null) return;
        a.runOnUiThread(() -> {
            if (tts != null) return;
            try {
                tts = new TextToSpeech(a.getApplicationContext(), status -> {
                    if (status != TextToSpeech.SUCCESS) { state = -2; return; }
                    try {
                        tts.setOnUtteranceProgressListener(new UtteranceProgressListener() {
                            @Override public void onStart(String id) { speaking = true; }
                            @Override public void onDone(String id) { speaking = false; }
                            @Override public void onError(String id) { speaking = false; }
                            @Override public void onStop(String id, boolean interrupted) { speaking = false; }
                        });
                        Locale ar = new Locale("ar");
                        int r = tts.isLanguageAvailable(ar);
                        if (r == TextToSpeech.LANG_MISSING_DATA || r == TextToSpeech.LANG_NOT_SUPPORTED) { state = -1; return; }
                        tts.setLanguage(ar);
                        arVoices.clear();
                        Set<Voice> vs = null; try { vs = tts.getVoices(); } catch (Throwable e) { }
                        if (vs != null) for (Voice v : vs) {
                            if (v == null || v.getLocale() == null || !"ar".equals(v.getLocale().getLanguage())) continue;
                            Set<String> f = v.getFeatures(); if (f != null && f.contains(TextToSpeech.Engine.KEY_FEATURE_NOT_INSTALLED)) continue;
                            arVoices.add(v);
                        }
                        state = 1;
                    } catch (Throwable e) { state = -1; }
                });
            } catch (Throwable e) { state = -2; }
        });
    }
    public static int state() { return state; }
    /* the Arabic voices: one line each, "name \t gender" (gender: m, f, or ? when the engine doesn't say) */
    public static String voices() {
        StringBuilder b = new StringBuilder();
        for (Voice v : arVoices) { String n = v.getName(), lo = n.toLowerCase(Locale.ROOT), g = "?";
            Set<String> f = v.getFeatures(); String fs = f == null ? "" : f.toString().toLowerCase(Locale.ROOT);
            if (lo.contains("female") || fs.contains("female")) g = "f"; else if (lo.contains("male") || fs.contains("male")) g = "m";
            b.append(n).append('\t').append(g).append('\n'); }
        return b.toString();
    }
    public static void voice(String name) {
        final TextToSpeech t = tts; if (t == null || name == null) return; chosen = name;
        for (Voice v : arVoices) if (v.getName().equals(name)) { try { t.setVoice(v); } catch (Throwable e) { } return; }
    }
    /* reads it now (what was being read stops: never a queue), rate 1 = the voice's own speed */
    public static void speak(String text, float rate) {
        final TextToSpeech t = tts; if (t == null || state != 1 || text == null) return;
        try { t.setSpeechRate(rate); Bundle p = new Bundle(); speaking = true; t.speak(text, TextToSpeech.QUEUE_FLUSH, p, "dub"); } catch (Throwable e) { speaking = false; }
    }
    public static void stop(int unused) { final TextToSpeech t = tts; speaking = false; if (t != null) try { t.stop(); } catch (Throwable e) { } }
    public static int speaking() { final TextToSpeech t = tts; boolean s = speaking; if (t != null) try { s = s || t.isSpeaking(); } catch (Throwable e) { } return s ? 1 : 0; }
    /* the TV's speech settings (to download the Arabic voice): its text-to-speech page, else installing its voices, else Settings */
    public static void openSettings(int unused) {
        final MainActivity a = MainActivity.self; if (a == null) return;
        a.runOnUiThread(() -> {
            String[] acts = { "com.android.settings.TTS_SETTINGS", TextToSpeech.Engine.ACTION_INSTALL_TTS_DATA, android.provider.Settings.ACTION_SETTINGS };
            for (String act : acts) { try { Intent i = new Intent(act); i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK); a.startActivity(i); return; } catch (Throwable e) { } }
        });
    }
}
