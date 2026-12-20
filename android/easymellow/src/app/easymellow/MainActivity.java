// GREEN PHONE EDIT: Easy Mellow phone app. Holds the loops, keeps the beat, plays to whatever speaker the phone uses.
package app.easymellow;

import android.app.*;
import android.content.*;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.hardware.usb.*;
import android.media.*;
import android.os.*;
import android.view.*;
import android.widget.*;
import java.io.*;

public final class MainActivity extends Activity implements Deck.Ear {
    static final String[] PAGE = { "Intro", "Verse", "Chorus", "Breakdown" }, PART = { "Drums", "Bass", "Hook", "Weird" };
    static final int[] FULL = { 0xFFFF7A5C, 0xFFFFBE28, 0xFF28B0A0, 0xFF9670DC }, PALE = { 0xFFFFD6CA, 0xFFFFECB8, 0xFFBEE8E2, 0xFFE0D4F6 };
    static final int INK = 0xFF2C223C, BG = 0xFFFFFAEE;
    static final String ALLOW = "app.easymellow.ALLOW_DECK";
    private volatile Mixer mix; private volatile AudioTrack track; private volatile boolean playing; private Thread band;
    private final Button[] pads = new Button[16]; private final byte[] shown = new byte[16];
    private TextView status; private ProgressBar beat; private Deck deck; private UsbManager usb;
    private final Handler ui = new Handler(Looper.getMainLooper()); private long wraps, lastHead;

    @Override public void onCreate(Bundle b) {
        super.onCreate(b);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON); setVolumeControlStream(AudioManager.STREAM_MUSIC);
        usb = (UsbManager) getSystemService(USB_SERVICE); build();
        new Thread(() -> { try { mix = new Mixer(load()); runOnUiThread(() -> { say(); if (resumed) startBand(); }); } catch (Exception e) { runOnUiThread(() -> status.setText("The loops did not load: " + e.getMessage())); } }, "load").start();
        IntentFilter f = new IntentFilter(ALLOW); f.addAction(UsbManager.ACTION_USB_DEVICE_DETACHED);
        if (Build.VERSION.SDK_INT >= 33) registerReceiver(news, f, Context.RECEIVER_EXPORTED); else registerReceiver(news, f);
    }

    private int dp(float v) { return Math.round(v * getResources().getDisplayMetrics().density); }
    private TextView label(String s, int size, boolean bold) { TextView t = new TextView(this); t.setText(s); t.setTextColor(INK); t.setTextSize(size); if (bold) t.setTypeface(Typeface.DEFAULT_BOLD); return t; }
    private void paint(int i, boolean lit, boolean edge) { GradientDrawable g = new GradientDrawable(); g.setCornerRadius(dp(16)); g.setColor(lit ? FULL[i % 4] : PALE[i % 4]); if (edge) g.setStroke(dp(3), INK); pads[i].setBackground(g); }

    private void build() {
        LinearLayout all = new LinearLayout(this); all.setOrientation(LinearLayout.VERTICAL); all.setBackgroundColor(BG); all.setPadding(dp(12), dp(12), dp(12), dp(12));
        all.setOnApplyWindowInsetsListener((v, in) -> { v.setPadding(dp(12) + in.getSystemWindowInsetLeft(), dp(12) + in.getSystemWindowInsetTop(), dp(12) + in.getSystemWindowInsetRight(), dp(12) + in.getSystemWindowInsetBottom()); return in; });
        all.addView(label("Easy Mellow", 30, true)); status = label("Loading the loops", 16, false); all.addView(status);
        beat = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal); beat.setMax(1000); beat.setProgressTintList(ColorStateList.valueOf(FULL[0])); all.addView(beat, new LinearLayout.LayoutParams(-1, dp(18)));
        for (int r = 0; r < 4; r++) {
            all.addView(label(PAGE[r], 14, true)); LinearLayout row = new LinearLayout(this);
            for (int c = 0; c < 4; c++) {
                int i = r * 4 + c; Button k = new Button(this); pads[i] = k; k.setText(PART[c]); k.setAllCaps(false); k.setTextColor(INK); k.setTextSize(14); k.setPadding(0, 0, 0, 0); k.setMinWidth(0); k.setMinimumWidth(0); k.setStateListAnimator(null);
                k.setContentDescription(PAGE[r] + " " + PART[c]); paint(i, false, false); k.setOnClickListener(v -> pressed(i));
                LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, -1, 1); p.setMargins(dp(3), dp(3), dp(3), dp(3)); row.addView(k, p);
            }
            all.addView(row, new LinearLayout.LayoutParams(-1, 0, 1));
        }
        Button stop = new Button(this); stop.setText("Stop everything"); stop.setAllCaps(false); stop.setTextColor(INK); stop.setTextSize(16); GradientDrawable g = new GradientDrawable(); g.setColor(0xFFFFFFFF); g.setCornerRadius(dp(16)); g.setStroke(dp(2), INK); stop.setBackground(g); stop.setStateListAnimator(null);
        stop.setOnClickListener(v -> { if (mix != null) mix.stopAll(); }); LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(-1, dp(52)); p.topMargin = dp(8); all.addView(stop, p);
        TextView c = label("Printer, scanner, typewriter and phone sounds are CC0, from Freesound. Modem sounds by ToneDeff BBS, CC BY 4.0, changed. github.com/tonedeffbbs/modem-handshakes", 11, false); c.setPadding(0, dp(6), 0, 0); all.addView(c);
        setContentView(all);
    }

    private short[][] load() throws IOException {
        short[][] o = new short[16][];
        for (int i = 0; i < 16; i++) try (InputStream in = getAssets().open(PAGE[i / 4].toLowerCase(java.util.Locale.ROOT) + "-" + PART[i % 4].toLowerCase(java.util.Locale.ROOT) + ".wav")) {
            ByteArrayOutputStream b = new ByteArrayOutputStream(); byte[] t = new byte[65536]; int n; while ((n = in.read(t)) > 0) b.write(t, 0, n);
            byte[] a = b.toByteArray(); int at = 12; // walk the WAV chunks to the sound
            while (!(a[at] == 'd' && a[at + 1] == 'a' && a[at + 2] == 't' && a[at + 3] == 'a')) at += 8 + size(a, at + 4);
            int len = size(a, at + 4) / 2; at += 8; o[i] = new short[len]; for (int k = 0; k < len; k++) o[i][k] = (short) ((a[at + k * 2] & 255) | (a[at + k * 2 + 1] << 8));
        }
        return o;
    }
    private static int size(byte[] a, int i) { return (a[i] & 255) | (a[i + 1] & 255) << 8 | (a[i + 2] & 255) << 16 | (a[i + 3] & 255) << 24; }

    /* sound */
    private void startBand() {
        if (playing || mix == null) return; playing = true;
        band = new Thread(() -> {
            android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_URGENT_AUDIO);
            int min = AudioTrack.getMinBufferSize(Mixer.RATE, AudioFormat.CHANNEL_OUT_MONO, AudioFormat.ENCODING_PCM_16BIT);
            AudioTrack t = new AudioTrack.Builder().setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
                .setAudioFormat(new AudioFormat.Builder().setSampleRate(Mixer.RATE).setChannelMask(AudioFormat.CHANNEL_OUT_MONO).setEncoding(AudioFormat.ENCODING_PCM_16BIT).build()).setBufferSizeInBytes(Math.max(min * 2, 8192)).build();
            base = mix.made(); wraps = lastHead = 0; track = t; t.play(); short[] b = new short[512];
            while (playing) { mix.mix(b, b.length); if (t.write(b, 0, b.length) < 0) break; }
            track = null; t.pause(); t.flush(); t.release();
        }, "band"); band.start();
    }
    private void stopBand() { playing = false; if (band != null) try { band.join(1000); } catch (InterruptedException e) { /* leaving anyway */ } band = null; }
    private volatile long base;
    private synchronized long played() { AudioTrack t = track; if (t == null) return Long.MAX_VALUE; try { long h = t.getPlaybackHeadPosition() & 0xFFFFFFFFL; if (h < lastHead) wraps += 1L << 32; lastHead = h; return base + wraps + h; } catch (IllegalStateException e) { return Long.MAX_VALUE; } }

    /* deck */
    @Override public void pressed(int pad) { Mixer m = mix; if (m != null) m.press(pad); }
    @Override public void link(boolean on) { linked = on; ui.post(this::say); }
    @Override public byte[] lights() { Mixer m = mix; return m == null ? new byte[16] : m.heard(played()); }
    private volatile boolean linked;
    private void say() { status.setText(mix == null ? "Loading the loops" : linked ? "Deck is plugged in" : deck != null ? "Deck found. Open Easy Mellow on it." : "Plug in a deck, or play it here"); }
    private void findDeck() {
        if (deck != null) return;
        for (UsbDevice d : usb.getDeviceList().values()) if (Deck.isDeck(d)) {
            if (!usb.hasPermission(d)) { if (asked) return; asked = true; usb.requestPermission(d, PendingIntent.getBroadcast(this, 0, new Intent(ALLOW).setPackage(getPackageName()), Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0)); return; }
            try { deck = new Deck(usb, d, this); } catch (Exception e) { status.setText("Deck problem: " + e.getMessage()); return; }
            say(); return;
        }
    }
    private boolean asked, resumed;
    private void dropDeck() { if (deck != null) deck.close(); deck = null; linked = false; say(); }
    private final BroadcastReceiver news = new BroadcastReceiver() { @Override public void onReceive(Context c, Intent i) { if (!resumed) return; if (UsbManager.ACTION_USB_DEVICE_DETACHED.equals(i.getAction())) { asked = false; dropDeck(); } else findDeck(); } };

    private int tick;
    private final Runnable eye = new Runnable() { @Override public void run() {
        if (mix != null) { long t = played(); byte[] s = mix.heard(t); boolean blink = (SystemClock.uptimeMillis() / 170) % 2 == 0;
            for (int i = 0; i < 16; i++) { byte v = (byte) (s[i] == 1 || s[i] == 3 ? (blink ? 4 : 5) : s[i]); if (v != shown[i]) { shown[i] = v; paint(i, v == 2 || v == 4, v != 0); } }
            float p = t == Long.MAX_VALUE ? -1 : mix.place(t); beat.setProgress(p < 0 ? 0 : Math.round(p * 1000)); }
        if (tick++ % 30 == 0 && resumed) findDeck(); ui.postDelayed(this, 33); } };
    @Override protected void onStart() { super.onStart(); resumed = true; asked = false; startBand(); ui.post(eye); }
    @Override protected void onStop() { resumed = false; ui.removeCallbacks(eye); if (mix != null) mix.cut(); stopBand(); dropDeck(); super.onStop(); }
    @Override protected void onDestroy() { unregisterReceiver(news); dropDeck(); super.onDestroy(); }
}
