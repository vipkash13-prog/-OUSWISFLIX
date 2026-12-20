package app.stremioorigin.tv;

import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.TextureView;
import android.view.ViewGroup;
import android.widget.FrameLayout;

import androidx.annotation.OptIn;
import androidx.media3.common.C;
import androidx.media3.common.MediaItem;
import androidx.media3.common.PlaybackException;
import androidx.media3.common.Player;
import androidx.media3.common.VideoSize;
import androidx.media3.common.util.UnstableApi;
import androidx.media3.datasource.DefaultDataSource;
import androidx.media3.datasource.DefaultHttpDataSource;
import androidx.media3.exoplayer.DefaultLoadControl;
import androidx.media3.exoplayer.DefaultRenderersFactory;
import androidx.media3.exoplayer.ExoPlayer;
import androidx.media3.exoplayer.source.DefaultMediaSourceFactory;
import androidx.media3.exoplayer.trackselection.DefaultTrackSelector;

/* OUSWISFLIX: the second channel of Live TV's two channels at once (src/screens/dualview.c). A small player of its own,
   apart from VideoPlane (the main picture, which it never touches): its picture on a TextureView, drawn in the app's
   window. The window is over both surfaces (the main picture's, and SDL's with the app's drawing, both under it), so
   the box is the last of its views (SDL's own clears the window where it is) and sits over everything the app draws:
   the app draws its frame and names round it, never on it. Until its first picture the box is kept a speck (its
   texture still made, so the player has somewhere to draw), and the app's "starting" card shows in its place. Kept light for a TV box: the picture at 720p at most, a small buffer, its sound off (not
   even decoded) unless it is the one heard, and it never takes the sound's focus from the main picture. Released whole
   when it closes, so its decoder and its connection to the server go at once. */
@OptIn(markerClass = UnstableApi.class)
public final class VideoPlane2 {
    private static ExoPlayer player;
    private static DefaultTrackSelector selector;
    private static FrameLayout box;
    private static TextureView view;
    private static final Handler ui = new Handler(Looper.getMainLooper());
    /* for the native side: 0 idle, 1 loading, 2 playing, 4 buffering, 5 ended, 6 error */
    private static volatile long state, firstFrame, vw, vh, gen;
    private static volatile String error = "";
    private static float[] place = { 0, 0, 0, 0 };
    private static boolean sound;

    private static void run(Runnable r) { if (Looper.myLooper() == Looper.getMainLooper()) r.run(); else ui.post(r); }

    private static void ensure() {
        MainActivity a = MainActivity.self; if (a == null || player != null) return;
        ViewGroup root = MainActivity.layout(); if (root == null) return;
        box = new FrameLayout(a); box.setClipChildren(true); box.setBackgroundColor(android.graphics.Color.BLACK);
        view = new TextureView(a);
        box.addView(view, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT, Gravity.CENTER));
        view.setOpaque(true);
        root.addView(box, new ViewGroup.LayoutParams(1, 1));   /* the last of the window's views: drawn after (over) the main picture's box; SDL's surface is over the whole window anyway */
        box.setVisibility(android.view.View.INVISIBLE);
        selector = new DefaultTrackSelector(a);
        selector.setParameters(selector.buildUponParameters().setMaxVideoSize(1280, 720).setTrackTypeDisabled(C.TRACK_TYPE_TEXT, true)
            .setTrackTypeDisabled(C.TRACK_TYPE_AUDIO, !sound).setTunnelingEnabled(false));
        DefaultRenderersFactory rf = new DefaultRenderersFactory(a).setEnableDecoderFallback(true);
        DefaultLoadControl lc = new DefaultLoadControl.Builder().setBufferDurationsMs(6000, 15000, 1500, 2500)
            .setTargetBufferBytes(8 * 1024 * 1024).setPrioritizeTimeOverSizeThresholds(false).build();
        DefaultHttpDataSource.Factory http = new DefaultHttpDataSource.Factory().setAllowCrossProtocolRedirects(true)
            .setUserAgent("StremioOrigin/1.1 (Android TV)").setConnectTimeoutMs(15000).setReadTimeoutMs(20000);
        DefaultMediaSourceFactory msf = new DefaultMediaSourceFactory(new DefaultDataSource.Factory(a, http));
        player = new ExoPlayer.Builder(a, rf).setTrackSelector(selector).setLoadControl(lc).setMediaSourceFactory(msf).build();
        player.setAudioAttributes(new androidx.media3.common.AudioAttributes.Builder().setUsage(C.USAGE_MEDIA).setContentType(C.AUDIO_CONTENT_TYPE_MOVIE).build(), false);   /* (never the sound's focus: that would pause the main picture) */
        player.setVideoTextureView(view);
        player.addListener(new Player.Listener() {
            @Override public void onPlaybackStateChanged(int s) { readState(); }
            @Override public void onIsPlayingChanged(boolean p) { readState(); }
            @Override public void onPlayerError(PlaybackException e) {
                error = e.getErrorCodeName() + (e.getCause() != null ? ": " + e.getCause().getClass().getSimpleName() : ""); state = 6;
                MainActivity.log("[video2] error " + error); }
            @Override public void onRenderedFirstFrame() { boolean first = firstFrame == 0; firstFrame = 1; if (first) { MainActivity.log("[video2] first picture"); applyPlace(); ui.postDelayed(VideoPlane2::report, 400); } }
            @Override public void onVideoSizeChanged(VideoSize s) { vw = s.width; vh = s.height; applyPlace(); }
        });
    }
    private static void readState() {
        ExoPlayer p = player; if (p == null || state == 6) return;
        int s = p.getPlaybackState();
        state = s == Player.STATE_IDLE ? 1 : s == Player.STATE_BUFFERING ? (firstFrame == 1 ? 4 : 1) : s == Player.STATE_ENDED ? 5 : 2;
    }

    /* ---- calls from the native side (any thread) ---- */
    public static void load(final String url) {
        state = 1; firstFrame = 0; vw = vh = 0; error = ""; gen++;
        MainActivity.log("[video2] load (live)");   /* (never the address: it carries the account) */
        run(() -> {
            ensure(); if (player == null) { state = 6; error = "no player"; return; }
            applyPlace();   /* (a new player after a stop: in the place last asked for) */
            selector.setParameters(selector.buildUponParameters().setTrackTypeDisabled(C.TRACK_TYPE_AUDIO, !sound));
            MediaItem.Builder b = new MediaItem.Builder().setUri(Uri.parse(url)).setLiveConfiguration(new MediaItem.LiveConfiguration.Builder().build());
            player.setVolume(sound ? 1f : 0f); player.setMediaItem(b.build()); player.setPlayWhenReady(true); player.prepare();
        });
    }
    /* closed: the player released (its decoder and its connection to the server go now), its view taken away */
    public static void stop() {
        state = 0; firstFrame = 0; gen++;
        run(() -> {
            if (player != null) { player.release(); player = null; MainActivity.log("[video2] released"); }
            ViewGroup root = MainActivity.layout(); if (root != null && box != null) root.removeView(box);
            box = null; view = null; selector = null; sound = false;
        });
    }
    /* heard or not: its sound track taken (decoded) only while it is the one heard */
    public static void sound(final int on) {
        sound = on != 0;
        run(() -> { if (player == null || selector == null) return;
            selector.setParameters(selector.buildUponParameters().setTrackTypeDisabled(C.TRACK_TYPE_AUDIO, !sound)); player.setVolume(sound ? 1f : 0f); });
    }
    /* its place, as fractions of the screen; w or h 0: hidden */
    public static void place(float x, float y, float w, float h) {
        final float[] p = { x, y, w, h }; run(() -> { place = p; applyPlace(); });
    }
    private static void applyPlace() {
        ViewGroup root = MainActivity.layout(); if (box == null || view == null || root == null) return;
        int W = root.getWidth(), H = root.getHeight(); if (W <= 0 || H <= 0) return;
        float[] p = place;
        if (p[2] <= 0 || p[3] <= 0) { box.setVisibility(android.view.View.INVISIBLE); return; }
        int bx = Math.round(p[0] * W), by = Math.round(p[1] * H), bw = Math.max(1, Math.round(p[2] * W)), bh = Math.max(1, Math.round(p[3] * H));
        if (firstFrame == 0) { bw = 2; bh = 2; }   /* (a speck until its first picture: the app's "starting" card shows there) */
        float ar = vw > 0 && vh > 0 ? (float) vw / vh : 16f / 9f; int fw, fh;   /* the whole picture inside the box, its shape kept */
        if ((float) bw / bh > ar) { fh = bh; fw = Math.round(bh * ar); } else { fw = bw; fh = Math.round(bw / ar); }
        ViewGroup.LayoutParams bl = box.getLayoutParams();
        box.setX(bx); box.setY(by); if (bl.width != bw || bl.height != bh) { bl.width = bw; bl.height = bh; box.setLayoutParams(bl); }
        FrameLayout.LayoutParams vl = (FrameLayout.LayoutParams) view.getLayoutParams();
        if (vl.width != fw || vl.height != fh) { vl.width = fw; vl.height = fh; view.setLayoutParams(vl); }
        if (box.getVisibility() != android.view.View.VISIBLE) box.setVisibility(android.view.View.VISIBLE);
        /* the window's see-through part (where the main picture's SurfaceView shows) worked out again with this box in its
           new place: a moved view does not ask for it by itself, and a stale one leaves the box unseen over the main picture */
        if (box.getParent() != null) box.getParent().requestTransparentRegion(box); root.requestLayout(); box.invalidate();
        MainActivity.log("[video2] place box " + bx + "," + by + " " + bw + "x" + bh + " frame " + fw + "x" + fh + " (root " + W + "x" + H + ")");
    }
    /* what the window holds once the first picture is in (the log: the test reads it) */
    private static void report() {
        ViewGroup root = MainActivity.layout(); if (box == null || view == null || root == null) return;
        MainActivity.log("[video2] in the window: view " + root.indexOfChild(box) + " of " + root.getChildCount() + ", shown " + box.isShown() + ", texture " + view.isAvailable()
            + ", at " + Math.round(box.getX()) + "," + Math.round(box.getY()) + " " + box.getWidth() + "x" + box.getHeight() + ", main picture's box view " + VideoPlane.boxIndex());
    }
    /* poll: state, first picture shown, width, height, the load it is (changes with each load or stop) */
    public static long[] poll() { return new long[] { state, firstFrame, vw, vh, gen }; }
    public static String text() { return error; }
    /* the app goes behind another one: the second channel goes (the native side sees it stopped and closes the view) */
    static void onStop() { if (player != null || state != 0) { MainActivity.log("[video2] the app is not seen: the second channel let go"); stop(); } }
}
