#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
"""Build the voice prompt pack (core/radio/voice.h) from the radio's Portuguese catalog and a codeplug's names.

    tools/voice_pack.py --po core/ui/lang/pt.po --yaml codeplug.yaml --out voice.bin [--voice Luciana] [--jobs 4]

Text to speech is macOS `say`; every recording goes through the firmware's own full-rate encoder
(tests/host/imbeVoiceGen), so the radio plays exactly what was built. Phrases (the menu texts) are recorded whole;
names (zones, channels, contacts) give words, spoken one by one on the radio. The words are split the way
ui_svc_speak splits them (core/ui/ui_svc_radio.c): change both together.
"""
import argparse, concurrent.futures as cf, os, re, struct, subprocess, sys, tempfile, wave

ALT = re.compile("\x1d(.*?)\x1e", re.S)

def first_alt(s):
    return ALT.sub(lambda m: m.group(1).split("\x1f")[0], s)

def fnv(b):
    h = 2166136261
    for c in b:
        if 65 <= c <= 90:
            c += 32
        h = ((h ^ c) * 16777619) & 0xFFFFFFFF
    return h

def key(text):
    return fnv(text.strip(" ").encode("latin-1", "replace"))

def is_alnum(ch):
    o = ord(ch)
    return ch.isdigit() or ("A" <= ch <= "Z") or ("a" <= ch <= "z") or o >= 0xC0

def words(text):
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if c in ".," and 0 < i < n - 1 and text[i - 1].isdigit() and text[i + 1].isdigit():
            out.append("ponto"); i += 1; continue
        if not is_alnum(c):
            i += 1; continue
        j, dig = i, c.isdigit()
        while j < n and is_alnum(text[j]) and text[j].isdigit() == dig:
            j += 1
        if dig and j - i > 2:
            out.extend(text[i:j])
        else:
            out.append(text[i:j])
        i = j
    return out

SAY = {
    "tg": "tê gê", "dmr": "dê eme erre", "vfo": "vê efe ó", "cc": "cê cê", "ts": "tê ésse", "fm": "efe eme",
    "id": "i dê", "ptt": "pê tê tê", "aprs": "a pê erre ésse", "ysf": "ípsilon ésse efe", "nxdn": "ene xis dê ene",
    "p25": "pê vinte e cinco", "dbm": "dê bê eme", "mhz": "mega-hertz", "khz": "quilo-hertz", "sms": "ésse eme ésse",
    "gps": "gê pê ésse", "usb": "u ésse bê", "rx": "erre xis", "tx": "tê xis", "bm": "brandmeister", "sfr": "ésse efe erre",
    "ok": "ó quei", "pmr446": "pê eme erre quatro quatro seis", "frs": "efe erre ésse", "ism": "i ésse eme",
    "lpd": "ele pê dê", "uhf": "u agá efe", "vhf": "vê agá efe", "dtmf": "dê tê eme efe", "ctcss": "cê tê cê ésse ésse",
    "dcs": "dê cê ésse", "qrv": "quê erre vê", "tot": "tê ó tê", "vox": "vóx", "cw": "cê dáblio", "lrrp": "ele erre erre pê",
    "ars": "a erre ésse", "aes": "a é ésse", "tle": "tê ele é", "ip": "i pê", "tftp": "tê efe tê pê", "led": "léd",
    "ponto": "ponto", "sp": "ésse pê", "rj": "erre jota", "mg": "eme gê", "pu2tqf": "pê u dois tê quê efe",
}

def speakable(t):
    w = t.strip()
    low = w.lower()
    if low in SAY:
        return SAY[low]
    if w.isalpha() and w.isupper() and len(w) <= 3:
        return " ".join(w)		# spelled: "TQF" -> "T Q F"
    return w

def phrase_text(t):
    out = []
    for tok in re.split(r"(\W+)", t):
        out.append(SAY.get(tok.lower(), tok) if tok.strip() else tok)
    return "".join(out).replace("...", "").replace("…", "")

def po_strings(path):
    text = open(path, encoding="utf-8").read()
    for m in re.finditer(r'msgstr ((?:"(?:[^"\\]|\\.)*"\s*)+)', text):
        s = "".join(re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(1)))
        s = bytes(s, "utf-8").decode("unicode_escape").encode("latin-1", "replace").decode("utf-8", "replace") if "\\x" in s else s.replace('\\"', '"').replace("\\n", " ")
        s = first_alt(s).strip()
        if s:
            yield s

def yaml_names(path):
    for m in re.finditer(r'name:\s*"([^"]+)"', open(path, encoding="utf-8").read()):
        yield m.group(1).strip()

def record(job):
    text, spoken, imbegen, voice, rate, tmp = job
    base = os.path.join(tmp, "%08x" % key(text))
    aiff, wav, pcm, imb, out = base + ".aiff", base + ".wav", base + ".pcm", base + ".imbe", base + "-d.wav"
    subprocess.run(["say", "-v", voice, "-r", str(rate), "-o", aiff, spoken.lstrip("-–— ") or spoken], check=True)	# a leading "-" reads as an option
    subprocess.run(["afconvert", "-f", "WAVE", "-d", "LEI16@8000", "-c", "1", aiff, wav], check=True)
    w = wave.open(wav); d = w.readframes(w.getnframes()); w.close()
    # trim leading/trailing silence
    samples = struct.unpack("<%dh" % (len(d) // 2), d)
    thr = 400
    a = next((i for i, v in enumerate(samples) if abs(v) > thr), 0)
    b = len(samples) - next((i for i, v in enumerate(reversed(samples)) if abs(v) > thr), 0)
    samples = samples[max(0, a - 160):min(len(samples), b + 320)]
    pad = (-len(samples)) % 160
    samples = list(samples) + [0] * pad
    open(pcm, "wb").write(struct.pack("<%dh" % len(samples), *samples))
    subprocess.run([imbegen, pcm, imb, out], check=True, capture_output=True)
    frames = open(imb, "rb").read()
    for f in (aiff, wav, pcm, imb, out):
        try: os.remove(f)
        except OSError: pass
    return text, frames

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--po", required=True)
    ap.add_argument("--yaml", action="append", default=[])
    ap.add_argument("--out", required=True)
    ap.add_argument("--voice", default="Luciana")
    ap.add_argument("--rate", type=int, default=190)
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--imbegen", default=os.path.join(os.path.dirname(__file__), "..", "tests", "host", "imbeVoiceGen"))
    ap.add_argument("--limit", type=int, default=2 * 1024 * 1024)
    a = ap.parse_args()

    items = {}		# hash -> (text, spoken)
    def add(text, spoken):
        k = key(text)
        if k not in items:
            items[k] = (text, spoken)
    phrases = list(po_strings(a.po))
    names = list(yaml_names(y) for y in a.yaml)
    names = [n for lst in names for n in lst]
    extra = ["ponto"] + [str(i) for i in range(100)] + [chr(c) for c in range(ord("a"), ord("z") + 1)]
    for p in phrases:
        if len(p) <= 40:
            add(p, phrase_text(p))
    vocab = set()
    for t in phrases + names + extra:
        for w in words(t):
            vocab.add(w if not w.isalpha() else w)
    for w in sorted(vocab, key=str.lower):
        add(w, speakable(w))
    print("itens:", len(items), "(frases", sum(1 for p in phrases if len(p) <= 40), "vocabulário", len(vocab), ")", flush=True)

    tmp = tempfile.mkdtemp(prefix="vp-")
    jobs = [(t, s, os.path.abspath(a.imbegen), a.voice, a.rate, tmp) for (t, s) in items.values()]
    rec = {}
    with cf.ThreadPoolExecutor(a.jobs) as ex:
        for i, (text, frames) in enumerate(ex.map(record, jobs)):
            rec[key(text)] = frames
            if i % 250 == 0:
                print(" ", i, "/", len(jobs), flush=True)
    keys = sorted(rec)
    head = 16 + 12 * len(keys)
    body, table = bytearray(), bytearray()
    for k in keys:
        f = rec[k]
        table += struct.pack("<IIHH", k, head + len(body), len(f) // 11, 0)
        body += f
    data = b"QVP1" + struct.pack("<III", len(keys), 0, 0) + table + body
    if len(data) > a.limit:
        sys.exit("pack too big: %d > %d" % (len(data), a.limit))
    open(a.out, "wb").write(data)
    secs = len(body) // 11 * 0.02
    print("pacote:", a.out, len(data), "bytes,", len(keys), "itens,", round(secs / 60, 1), "min de fala")

if __name__ == "__main__":
    main()
