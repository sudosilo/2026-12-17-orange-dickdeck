// GREEN PHONE EDIT: talks to the deck over USB-C. The deck shows up as a plain USB serial device.
package app.easymellow;

import android.hardware.usb.*;
import java.nio.charset.StandardCharsets;

final class Deck {
    interface Ear { void pressed(int pad); void link(boolean on); byte[] lights(); }
    static final int VENDOR = 0x303A;
    private final UsbDeviceConnection wire; private final UsbInterface face; private UsbEndpoint in, out;
    private volatile boolean open = true; private final Ear ear;

    static boolean isDeck(UsbDevice d) { return d != null && d.getVendorId() == VENDOR && dataFace(d) != null; }
    private static UsbInterface dataFace(UsbDevice d) {
        for (int i = 0; i < d.getInterfaceCount(); i++) if (d.getInterface(i).getInterfaceClass() == UsbConstants.USB_CLASS_CDC_DATA) return d.getInterface(i);
        return null;
    }

    Deck(UsbManager usb, UsbDevice d, Ear ear) throws Exception {
        this.ear = ear; face = dataFace(d); wire = usb.openDevice(d);
        if (wire == null) throw new Exception("could not open the deck");
        if (!wire.claimInterface(face, true)) { wire.close(); throw new Exception("the deck is busy"); }
        for (int i = 0; i < face.getEndpointCount(); i++) { UsbEndpoint e = face.getEndpoint(i); if (e.getType() != UsbConstants.USB_ENDPOINT_XFER_BULK) continue; if (e.getDirection() == UsbConstants.USB_DIR_IN) in = e; else out = e; }
        if (in == null || out == null) { close(); throw new Exception("that device has no serial port"); }
        // The modem control lines are left alone on purpose: toggling them restarts the deck.
        new Thread(this::listen, "deck-in").start(); new Thread(this::talk, "deck-out").start();
    }

    private void listen() {
        byte[] b = new byte[64]; StringBuilder s = new StringBuilder(); long last = 0; boolean on = false;
        while (open) {
            int n = wire.bulkTransfer(in, b, b.length, 250); long now = System.currentTimeMillis();
            for (int i = 0; i < n; i++) {
                char c = (char) (b[i] & 255);
                if (c != '\n' && c != '\r') { if (s.length() < 40) s.append(c); continue; }
                String l = s.toString(); s.setLength(0);
                if (!l.startsWith("EM1 ")) continue;
                last = now; if (!on) { on = true; ear.link(true); }
                if (l.startsWith("EM1 P ")) try { ear.pressed(Integer.parseInt(l.substring(6).trim())); } catch (NumberFormatException e) { /* a garbled line */ }
            }
            if (on && now - last > 3000) { on = false; ear.link(false); }
        }
    }

    private void talk() {
        byte[] was = new byte[0]; long sent = 0;
        while (open) {
            byte[] now = ear.lights(); long t = System.currentTimeMillis();
            if (!java.util.Arrays.equals(now, was) || t - sent > 600) {
                StringBuilder s = new StringBuilder("EM1 S "); for (byte v : now) s.append((char) ('0' + v)); s.append('\n');
                byte[] b = s.toString().getBytes(StandardCharsets.US_ASCII);
                if (wire.bulkTransfer(out, b, b.length, 200) == b.length) was = now;
                sent = t;
            }
            try { Thread.sleep(25); } catch (InterruptedException e) { return; }
        }
    }

    void close() { if (!open) return; open = false; try { wire.releaseInterface(face); } catch (Exception e) { /* already gone */ } wire.close(); }
}
