#include "ShareServer.h"
#include "third_party/qrcodegen.hpp"

using namespace juce;

namespace cntnt
{
String ShareServer::lanAddress()
{
    // prefer private ranges a phone on the same Wi-Fi can reach
    Array<IPAddress> all; IPAddress::findAllAddresses (all, false);
    String best;
    for (auto& a : all)
    {
        const auto s = a.toString();
        if (s.startsWith ("127.") || s.startsWith ("169.254.")) continue;
        const bool priv = s.startsWith ("192.168.") || s.startsWith ("10.")
                       || (s.startsWith ("172.") && s.fromFirstOccurrenceOf (".", false, false).upToFirstOccurrenceOf (".", false, false).getIntValue() >= 16
                                                 && s.fromFirstOccurrenceOf (".", false, false).upToFirstOccurrenceOf (".", false, false).getIntValue() <= 31);
        if (priv && (best.isEmpty() || s.startsWith ("192.168."))) best = s;
        else if (best.isEmpty()) best = s;
    }
    return best;
}

Image ShareServer::qrImage (const String& text, int m)
{
    using qrcodegen::QrCode;
    const QrCode qr = QrCode::encodeText (text.toRawUTF8(), QrCode::Ecc::MEDIUM);
    const int n = qr.getSize(), border = 3, size = (n + border * 2) * m;
    Image img (Image::ARGB, size, size, true);
    Graphics g (img);
    g.fillAll (Colours::white);
    g.setColour (Colours::black);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            if (qr.getModule (x, y)) g.fillRect ((x + border) * m, (y + border) * m, m, m);
    return img;
}

String ShareServer::share (const File& video, const String& t, const String& plat, const String& uploadHint)
{
    stop();
    {
        const ScopedLock l (lock);
        file = video; title = t; platform = plat; hint = uploadHint;
        Random r; key = String::toHexString (r.nextInt64()).substring (0, 10);
    }
    listener = std::make_unique<StreamingSocket>();
    for (int p = 47810; p < 47830; ++p)
        if (listener->createListener (p)) { port = p; break; }
    if (port == 0) { listener.reset(); return {}; }
    const auto ip = lanAddress();
    if (ip.isEmpty()) { listener.reset(); return {}; }
    address = "http://" + ip + ":" + String (port) + "/" + key;
    downloads = 0;
    running = true;
    startThread();
    return address;
}

void ShareServer::stop()
{
    running = false;
    if (listener) listener->close();
    stopThread (2000);
    for (int i = 0; i < 300 && workers.load() > 0; ++i) Thread::sleep (10);   // let open transfers end
    listener.reset();
    port = 0; address = {};
}

void ShareServer::run()
{
    while (! threadShouldExit())
    {
        std::shared_ptr<StreamingSocket> client (listener ? listener->waitForNextConnection() : nullptr);
        if (client == nullptr || threadShouldExit()) break;
        // one short-lived thread per connection: phones open several byte-range requests at once
        ++workers;
        Thread::launch ([this, client] { handle (*client); client->close(); --workers; });
    }
}

static String mimeHeader (int code, const String& type, int64 len, const String& extra = {})
{
    const char* reason = code == 200 ? "OK" : code == 206 ? "Partial Content" : code == 404 ? "Not Found" : "Range Not Satisfiable";
    return "HTTP/1.1 " + String (code) + " " + reason + "\r\nContent-Type: " + type + "\r\nContent-Length: " + String (len)
         + "\r\nCache-Control: no-store\r\nConnection: close\r\n" + extra + "\r\n";
}

void ShareServer::handle (StreamingSocket& s)
{
    // read the request head
    MemoryBlock req; char buf[2048];
    for (int tries = 0; tries < 50; ++tries)
    {
        if (s.waitUntilReady (true, 2000) <= 0) break;
        const int n = s.read (buf, sizeof (buf), false);
        if (n <= 0) break;
        req.append (buf, (size_t) n);
        if (req.toString().contains ("\r\n\r\n") || req.getSize() > 16384) break;
    }
    const String head = req.toString();
    const String line = head.upToFirstOccurrenceOf ("\r\n", false, false);
    const String path = line.fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false);
    String k, t, pl, hn; File f;
    { const ScopedLock l (lock); k = key; f = file; }

    auto send = [&] (const String& h, const void* body, size_t len)
    {
        s.write (h.toRawUTF8(), (int) h.getNumBytesAsUTF8());
        if (body && len) s.write (body, (int) len);
    };

    if (path == "/" + k || path == "/" + k + "/")
    {
        const String html = page();
        send (mimeHeader (200, "text/html; charset=utf-8", (int64) html.getNumBytesAsUTF8()), html.toRawUTF8(), html.getNumBytesAsUTF8());
        return;
    }
    if (path.startsWith ("/" + k + "/video.mp4") || path.startsWith ("/" + k + "/download"))
    {
        FileInputStream in (f);
        if (! in.openedOk()) { send (mimeHeader (404, "text/plain", 9), "Not found", 9); return; }
        const int64 total = in.getTotalLength();
        int64 start = 0, end = total - 1; bool partial = false;
        // iPhones play video with byte ranges
        auto rangeLine = StringArray::fromLines (head).joinIntoString ("\n");
        const int ri = rangeLine.indexOfIgnoreCase ("\nRange: bytes=");
        if (ri >= 0)
        {
            const String r = rangeLine.substring (ri + 14).upToFirstOccurrenceOf ("\n", false, false).trim();
            const String a = r.upToFirstOccurrenceOf ("-", false, false), b = r.fromFirstOccurrenceOf ("-", false, false);
            if (a.isNotEmpty()) start = a.getLargeIntValue();
            if (b.isNotEmpty()) end = jmin (total - 1, b.getLargeIntValue());
            else if (a.isEmpty()) { start = total - b.getLargeIntValue(); }
            partial = true;
            if (start > end || start >= total) { send (mimeHeader (416, "text/plain", 0, "Content-Range: bytes */" + String (total) + "\r\n"), nullptr, 0); return; }
        }
        const bool dl = path.startsWith ("/" + k + "/download");
        String extra = "Accept-Ranges: bytes\r\n";
        if (partial) extra += "Content-Range: bytes " + String (start) + "-" + String (end) + "/" + String (total) + "\r\n";
        if (dl) extra += "Content-Disposition: attachment; filename=\"" + f.getFileName().replace ("\"", "") + "\"\r\n";
        const int64 len = end - start + 1;
        send (mimeHeader (partial ? 206 : 200, "video/mp4", len, extra), nullptr, 0);
        in.setPosition (start);
        HeapBlock<char> chunk (65536);
        int64 left = len;
        while (left > 0 && running.load())
        {
            const int n = in.read (chunk, (int) jmin ((int64) 65536, left));
            if (n <= 0 || s.write (chunk, n) != n) break;
            left -= n;
        }
        if (dl && left == 0) ++downloads;
        return;
    }
    const String nf = "<h1>Gone</h1><p>This CNTNT link has closed.</p>";
    send (mimeHeader (404, "text/html; charset=utf-8", (int64) nf.getNumBytesAsUTF8()), nf.toRawUTF8(), nf.getNumBytesAsUTF8());
}

String ShareServer::page() const
{
    String t, pl, h, k;
    { const ScopedLock l (lock); t = title; pl = platform; h = hint; k = key; }
    auto esc = [] (String s) { return s.replace ("&", "&amp;").replace ("<", "&lt;").replace (">", "&gt;").replace ("\"", "&quot;"); };
    return R"(<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>CNTNT</title><style>
html,body{margin:0;background:#000;color:#fff;font-family:Helvetica,Arial,sans-serif}
.top{display:flex;justify-content:space-between;align-items:center;padding:16px 18px}
.logo{font-weight:900;font-size:22px;letter-spacing:-0.04em}
.gone{font-size:12px;color:#c9cdd6}
video{display:block;width:100%;max-height:68vh;background:#1d31cf;object-fit:contain}
.info{padding:18px}
h1{margin:0;font-size:28px;letter-spacing:-0.035em;line-height:1.05}
.sub{color:#c9cdd6;font-size:13px;margin-top:6px}
a.btn{display:block;margin:18px 0 10px;padding:16px;text-align:center;background:#1d31cf;color:#fff;text-decoration:none;font-weight:700;font-size:17px}
ol{color:#c9cdd6;font-size:14px;line-height:1.5;padding-left:20px}
</style></head><body>
<div class="top"><div class="logo">CNTNT</div><div class="gone">Gone when CNTNT closes</div></div>
<video src="/)" + k + R"(/video.mp4" controls playsinline loop></video>
<div class="info"><h1>)" + esc (t) + R"(</h1><div class="sub">Sized for )" + esc (pl) + R"(</div>
<a class="btn" href="/)" + k + R"(/download">Save video</a>
<ol><li>Tap <b>Save video</b>. On iPhone, open the download and tap Share &gt; Save Video.</li>
<li>)" + esc (h) + R"(</li></ol></div></body></html>)";
}
} // namespace cntnt
