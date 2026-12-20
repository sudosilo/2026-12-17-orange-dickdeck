// GREEN PHONE EDIT: Easy Mellow clock and mixer. Plain Java, so it can be tested without a phone.
package app.easymellow;

import java.util.ArrayDeque;

/** Sixteen loops, four parts. One loop per part at a time. Every change waits for the bar line. */
final class Mixer {
    static final int RATE = 44100, PADS = 16, PARTS = 4, OFF = 0, WAITING = 1, PLAYING = 2, STOPPING = 3;
    private static final int KEEP = -2, NONE = -1, FADE = 256;
    final short[][] loops;
    final int loopLen, barLen;
    private final int[] cur = { NONE, NONE, NONE, NONE }, next = { KEEP, KEEP, KEEP, KEEP };
    private long made;          // frames handed to the speaker so far
    private long start;         // where bar one began
    private final ArrayDeque<Object[]> log = new ArrayDeque<>();

    Mixer(short[][] loops) {
        this.loops = loops; loopLen = loops[0].length; barLen = loopLen / 2;
        for (short[] l : loops) if (l.length != loopLen) throw new IllegalArgumentException("loops differ in length");
    }

    /** Pads run four to a page: drums, bass, hook, weird. */
    synchronized void press(int pad) {
        if (pad < 0 || pad >= PADS) return;
        int part = pad % PARTS;
        boolean quiet = true;
        for (int p = 0; p < PARTS; p++) if (cur[p] != NONE || next[p] >= 0) quiet = false;
        int want = next[part] == KEEP ? cur[part] : next[part];
        int to = want == pad ? NONE : pad;
        next[part] = to == cur[part] ? KEEP : to;
        if (quiet) { start = made; }       // nothing is playing, so bar one is right now
        note();
    }

    synchronized void stopAll() { for (int p = 0; p < PARTS; p++) next[p] = cur[p] == NONE ? KEEP : NONE; note(); }

    /** Silence right now, used when the app goes away. */
    synchronized void cut() { for (int p = 0; p < PARTS; p++) { cur[p] = NONE; next[p] = KEEP; } fade = null; log.clear(); note(); }
    synchronized long made() { return made; }

    private byte[] state() {
        byte[] s = new byte[PADS];
        for (int p = 0; p < PARTS; p++) {
            if (cur[p] >= 0) s[cur[p]] = (byte) (next[p] == KEEP ? PLAYING : STOPPING);
            if (next[p] >= 0) s[next[p]] = WAITING;
        }
        return s;
    }
    private void note() { log.add(new Object[] { made, state() }); }

    /** What the ear is hearing now, given how many frames have left the speaker. */
    synchronized byte[] heard(long played) {
        while (log.size() > 1) {
            Object[] first = log.pollFirst();
            if ((Long) log.peekFirst()[0] > played) { log.addFirst(first); break; }
        }
        return log.isEmpty() ? state() : (byte[]) log.peekFirst()[1];
    }
    /** 0 to 1 through the two bars, or -1 when silent. */
    synchronized float place(long played) {
        boolean on = false; for (int c : cur) if (c >= 0) on = true;
        return on && played >= start ? ((played - start) % loopLen) / (float) loopLen : -1;
    }

    synchronized void mix(short[] out, int frames) {
        int done = 0;
        while (done < frames) {
            long in = made - start; int at = (int) (in % loopLen), toBar = barLen - at % barLen;
            boolean line = at % barLen == 0;
            int[] old = null;
            if (line) {
                boolean change = false; for (int n : next) if (n != KEEP) change = true;
                if (change) { old = cur.clone(); for (int p = 0; p < PARTS; p++) if (next[p] != KEEP) { cur[p] = next[p]; next[p] = KEEP; } note(); }
            }
            int n = Math.min(frames - done, toBar);
            if (old != null) fade = old;
            for (int i = 0; i < n; i++) {
                int bar = at % barLen + i, pos = at + i; float v = 0;
                for (int p = 0; p < PARTS; p++) {
                    if (cur[p] >= 0) { float g = fade != null && bar < FADE && fade[p] != cur[p] ? bar / (float) FADE : 1; v += loops[cur[p]][pos] * g; }
                    if (fade != null && bar < FADE && fade[p] >= 0 && fade[p] != cur[p]) v += loops[fade[p]][pos] * (1 - bar / (float) FADE);
                }
                if (bar == FADE) fade = null;
                v /= 32768f; float a = Math.abs(v);
                if (a > .7f) v = Math.signum(v) * (.7f + .28f * (float) Math.tanh((a - .7f) / .28f));
                out[done + i] = (short) (v * 32767);
            }
            done += n; made += n;
        }
    }
    private int[] fade;
}
