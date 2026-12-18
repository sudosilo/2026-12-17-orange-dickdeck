# Builds airhunt-words.h, the Air Hunt dictionary that lives inside the game's flash.
# Words come from the dwyl english-words list (words_alpha.txt, Unlicense) and are picked and
# ranked by how common they are with the wordfreq package (Robyn Speer, data under CC BY-SA 4.0).
# Run: python3 -I airhunt-make-words.py words_alpha.txt airhunt-words.h
import codecs
import sys

import wordfreq

COUNT = 30000
BLOCK = 64
# a few slurs kept out of the game, written in rot13 so they do not sit in the repo as plain text
BLOCKED = {codecs.decode(w, "rot13") for w in [
    "avttre", "avttn", "snttbg", "snt", "ergneq", "fcvp", "puvax", "xvxr", "jrgonpx", "gnaal",
    "pbba", "tbbx", "qlxr", "genaal", "fyhg", "phag", "jubernl",
]}

def main():
    alpha = set()
    with open(sys.argv[1], encoding="utf-8") as f:
        for line in f:
            w = line.strip().lower()
            if w:
                alpha.add(w)
    picked = []
    for w in wordfreq.top_n_list("en", 200000):
        if not (3 <= len(w) <= 10) or not w.isascii() or not w.isalpha() or not w.islower():
            continue
        if w not in alpha or w in BLOCKED:
            continue
        picked.append(w)
        if len(picked) == COUNT:
            break
    rank = {w: i for i, w in enumerate(picked)}
    words = sorted(picked)

    def tier(w):
        r = rank[w]
        return 0 if r < 5000 else 1 if r < 15000 else 2 if r < 24000 else 3

    data = bytearray()
    index = []
    tiers = bytearray((len(words) + 3) // 4)
    prev = ""
    for i, w in enumerate(words):
        if i % BLOCK == 0:
            index.append(len(data))
            prev = ""
        p = 0
        while p < len(prev) and p < len(w) and prev[p] == w[p] and p < 15:
            p += 1
        suf = w[p:]
        data.append((p << 4) | len(suf))
        data += suf.encode()
        tiers[i // 4] |= tier(w) << ((i % 4) * 2)
        prev = w

    out = []
    out.append("// Air Hunt dictionary, made by airhunt-make-words.py. Do not edit by hand.")
    out.append("// Words: dwyl english-words (Unlicense), chosen and ranked with wordfreq (CC BY-SA 4.0).")
    out.append("// Sorted words, front coded: one byte per word (shared letters with the word before in the high four bits,")
    out.append("// new letters in the low four bits) then the new letters. Every block of %d words starts fresh." % BLOCK)
    out.append("#pragma once")
    out.append("#include <stdint.h>")
    out.append("#define AH_NWORDS %d" % len(words))
    out.append("#define AH_BLOCK %d" % BLOCK)
    out.append("#define AH_NBLOCK %d" % len(index))
    def arr(name, typ, vals, per):
        out.append("static const %s %s[] = {" % (typ, name))
        for k in range(0, len(vals), per):
            out.append("  " + ",".join(str(v) for v in vals[k:k + per]) + ",")
        out.append("};")
    arr("AH_DATA", "uint8_t", list(data), 32)
    arr("AH_INDEX", "uint32_t", index, 16)
    arr("AH_TIER", "uint8_t", list(tiers), 32)
    with open(sys.argv[2], "w") as f:
        f.write("\n".join(out) + "\n")
    print(len(words), "words,", len(data), "bytes of words,", len(index), "blocks")

main()
